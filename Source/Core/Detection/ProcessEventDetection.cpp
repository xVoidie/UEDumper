#include "Core/Detection/ProcessEventDetection.hpp"

#include "Core/Base/Logger.hpp"
#include "Core/Engine/Engine.hpp"
#include "Core/Objects/UFunction.hpp"
#include "Core/Objects/UObject.hpp"

#include <capstone/capstone.h>

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <deque>
#include <set>
#include <span>
#include <unordered_map>
#include <vector>

namespace
{
	constexpr int maximumVtableEntries = 512;
	constexpr size_t nativeCheckRange = 0x400;
	constexpr size_t functionScanRange = 0xF00;
	constexpr uint32_t nativeFlag = 0x400;
	constexpr uint32_t hasOutParmsFlag = 0x400000;
	constexpr std::string_view canJumpFunctionName = "Function /Script/Engine.Character.CanJump";
	constexpr int maximumCallDepth = 10;
	constexpr size_t calleeScanRange = 0x600;
	constexpr size_t maximumCalleeInstructions = 400;

	enum class RegisterValue
	{
		Object,
		Vtable,
		StackAddress,
	};

	using RegisterValues = std::unordered_map<x86_reg, RegisterValue>;

	struct PendingFunction
	{
		uint64_t address = 0;
		int depth = 0;
	};

	x86_reg FullRegister(const x86_reg reg)
	{
		static const std::unordered_map<x86_reg, x86_reg> parents{
			{ X86_REG_EAX, X86_REG_RAX },
			{ X86_REG_AX, X86_REG_RAX },
			{ X86_REG_AL, X86_REG_RAX },
			{ X86_REG_AH, X86_REG_RAX },
			{ X86_REG_EBX, X86_REG_RBX },
			{ X86_REG_BX, X86_REG_RBX },
			{ X86_REG_BL, X86_REG_RBX },
			{ X86_REG_BH, X86_REG_RBX },
			{ X86_REG_ECX, X86_REG_RCX },
			{ X86_REG_CX, X86_REG_RCX },
			{ X86_REG_CL, X86_REG_RCX },
			{ X86_REG_CH, X86_REG_RCX },
			{ X86_REG_EDX, X86_REG_RDX },
			{ X86_REG_DX, X86_REG_RDX },
			{ X86_REG_DL, X86_REG_RDX },
			{ X86_REG_DH, X86_REG_RDX },
			{ X86_REG_ESI, X86_REG_RSI },
			{ X86_REG_SI, X86_REG_RSI },
			{ X86_REG_SIL, X86_REG_RSI },
			{ X86_REG_EDI, X86_REG_RDI },
			{ X86_REG_DI, X86_REG_RDI },
			{ X86_REG_DIL, X86_REG_RDI },
			{ X86_REG_EBP, X86_REG_RBP },
			{ X86_REG_BP, X86_REG_RBP },
			{ X86_REG_BPL, X86_REG_RBP },
			{ X86_REG_R8D, X86_REG_R8 },
			{ X86_REG_R8W, X86_REG_R8 },
			{ X86_REG_R8B, X86_REG_R8 },
			{ X86_REG_R9D, X86_REG_R9 },
			{ X86_REG_R9W, X86_REG_R9 },
			{ X86_REG_R9B, X86_REG_R9 },
			{ X86_REG_R10D, X86_REG_R10 },
			{ X86_REG_R10W, X86_REG_R10 },
			{ X86_REG_R10B, X86_REG_R10 },
			{ X86_REG_R11D, X86_REG_R11 },
			{ X86_REG_R11W, X86_REG_R11 },
			{ X86_REG_R11B, X86_REG_R11 },
			{ X86_REG_R12D, X86_REG_R12 },
			{ X86_REG_R12W, X86_REG_R12 },
			{ X86_REG_R12B, X86_REG_R12 },
			{ X86_REG_R13D, X86_REG_R13 },
			{ X86_REG_R13W, X86_REG_R13 },
			{ X86_REG_R13B, X86_REG_R13 },
			{ X86_REG_R14D, X86_REG_R14 },
			{ X86_REG_R14W, X86_REG_R14 },
			{ X86_REG_R14B, X86_REG_R14 },
			{ X86_REG_R15D, X86_REG_R15 },
			{ X86_REG_R15W, X86_REG_R15 },
			{ X86_REG_R15B, X86_REG_R15 },
		};

		const auto parent = parents.find(reg);

		return parent == parents.end() ? reg : parent->second;
	}

	bool Holds(const RegisterValues& values, const x86_reg reg, const RegisterValue value)
	{
		const auto found = values.find(FullRegister(reg));

		return found != values.end() && found->second == value;
	}

	void ClobberCallRegisters(RegisterValues& values)
	{
		for (const x86_reg reg : { X86_REG_RAX, X86_REG_RCX, X86_REG_RDX, X86_REG_R8, X86_REG_R9, X86_REG_R10, X86_REG_R11 })
			values.erase(reg);
	}

	std::optional<int> VirtualCallIndex(const cs_x86_op& operand, const RegisterValues& values)
	{
		const bool throughVtable = operand.type == X86_OP_MEM && operand.mem.index == X86_REG_INVALID && Holds(values, operand.mem.base, RegisterValue::Vtable);

		if (!throughVtable || operand.mem.disp < 0 || operand.mem.disp % sizeof(uint64_t) != 0)
			return std::nullopt;

		const auto index = static_cast<int>(operand.mem.disp / sizeof(uint64_t));

		return index < maximumVtableEntries ? std::optional(index) : std::nullopt;
	}

	std::optional<int> FindProcessEventCall(csh disassembler, const Process& process, const uint64_t function, std::deque<PendingFunction>& pending, const int depth)
	{
		std::vector<uint8_t> code(calleeScanRange);
		process.Read(function, code.data(), code.size());

		cs_insn* instruction = cs_malloc(disassembler);
		const uint8_t* cursor = code.data();
		size_t remaining = code.size();
		uint64_t address = function;

		RegisterValues values{ { X86_REG_RCX, RegisterValue::Object } };
		bool calledDirectly = false;
		std::optional<int> index;

		for (size_t count = 0; count < maximumCalleeInstructions && cs_disasm_iter(disassembler, &cursor, &remaining, &address, instruction); count++)
		{
			const auto& details = instruction->detail->x86;
			const auto id = static_cast<x86_insn>(instruction->id);

			if (id == X86_INS_RET || id == X86_INS_INT3)
				break;

			if (id == X86_INS_CALL || id == X86_INS_JMP)
			{
				const cs_x86_op& target = details.operands[0];
				const bool passesObject = Holds(values, X86_REG_RCX, RegisterValue::Object);

				if (id == X86_INS_CALL && passesObject && Holds(values, X86_REG_R8, RegisterValue::StackAddress) && calledDirectly)
				{
					index = VirtualCallIndex(target, values);

					if (index)
						break;
				}

				const bool directTarget = target.type == X86_OP_IMM;
				const auto targetAddress = static_cast<uint64_t>(target.imm);
				const bool leavesFunction = directTarget && (targetAddress < function || targetAddress >= function + calleeScanRange);

				if (directTarget && passesObject && (id == X86_INS_CALL || leavesFunction) && depth < maximumCallDepth && process.IsInsideMainModule(targetAddress))
					pending.push_back({ targetAddress, depth + 1 });

				if (id == X86_INS_JMP && (!directTarget || leavesFunction))
					break;

				if (id == X86_INS_CALL)
				{
					ClobberCallRegisters(values);
					calledDirectly = calledDirectly || directTarget;
				}

				continue;
			}

			const bool stackAddress = id == X86_INS_LEA && details.operands[0].type == X86_OP_REG && details.operands[1].mem.index == X86_REG_INVALID &&
			                          (details.operands[1].mem.base == X86_REG_RSP || details.operands[1].mem.base == X86_REG_RBP);

			if (stackAddress)
			{
				values[FullRegister(details.operands[0].reg)] = RegisterValue::StackAddress;
				continue;
			}

			const bool registerMove = id == X86_INS_MOV && details.op_count == 2 && details.operands[0].type == X86_OP_REG && details.operands[0].size == sizeof(uint64_t);

			if (registerMove)
			{
				const x86_reg destination = FullRegister(details.operands[0].reg);
				const cs_x86_op& source = details.operands[1];

				std::optional<RegisterValue> moved;

				if (source.type == X86_OP_REG)
				{
					if (const auto found = values.find(FullRegister(source.reg)); found != values.end())
						moved = found->second;
				}
				else if (source.type == X86_OP_MEM && source.mem.index == X86_REG_INVALID && source.mem.disp == 0 && Holds(values, source.mem.base, RegisterValue::Object))
				{
					moved = RegisterValue::Vtable;
				}

				if (moved)
					values[destination] = *moved;
				else
					values.erase(destination);

				continue;
			}

			cs_regs readRegisters{};
			cs_regs writtenRegisters{};
			uint8_t readCount = 0;
			uint8_t writtenCount = 0;

			if (cs_regs_access(disassembler, instruction, readRegisters, &readCount, writtenRegisters, &writtenCount) != CS_ERR_OK)
				continue;

			for (uint8_t written = 0; written < writtenCount; written++)
				values.erase(FullRegister(static_cast<x86_reg>(writtenRegisters[written])));
		}

		cs_free(instruction, 1);

		return index;
	}

	std::optional<int> FindIndexThroughCanJump(Engine& engine)
	{
		const auto& process = engine.GetProcess();

		if (engine.Offsets().function.func < 0)
			return std::nullopt;

		const auto canJump = engine.FindObject(canJumpFunctionName);
		if (!canJump)
			return std::nullopt;

		const uint64_t execCanJump = canJump->As<UFunction>().NativeFunction();
		if (!process.IsInsideMainModule(execCanJump))
			return std::nullopt;

		csh disassembler = 0;
		if (cs_open(CS_ARCH_X86, CS_MODE_64, &disassembler) != CS_ERR_OK)
			return std::nullopt;

		cs_option(disassembler, CS_OPT_DETAIL, CS_OPT_ON);

		std::deque<PendingFunction> pending{ { execCanJump, 0 } };
		std::set<uint64_t> visited;
		std::optional<int> index;

		while (!pending.empty() && !index)
		{
			const auto [function, depth] = pending.front();
			pending.pop_front();

			if (!visited.insert(function).second)
				continue;

			index = FindProcessEventCall(disassembler, process, function, pending, depth);
		}

		cs_close(&disassembler);

		if (index)
			Logger::Log(LogLevel::Info, "DETECTION", "ProcessEvent is at vtable index 0x%X, found through ACharacter::execCanJump (RVA 0x%llX)", *index, static_cast<unsigned long long>(execCanJump - process.MainModule().baseAddress));

		return index;
	}

	uint32_t ReadUInt32(const std::span<const uint8_t> code, const size_t offset)
	{
		uint32_t value = 0;
		std::memcpy(&value, code.data() + offset, sizeof(value));

		return value;
	}

	bool IsTestOperand(const uint8_t modrm)
	{
		const bool usesSib = (modrm & 7) == 4;
		const bool hasTestOpcode = ((modrm >> 3) & 7) == 0;

		return hasTestOpcode && !usesSib;
	}

	bool HasFlagTest(const std::span<const uint8_t> code, const int flagsOffset, const uint32_t mask)
	{
		const int byteIndex = std::countr_zero(mask) / 8;
		const auto byteMask = static_cast<uint8_t>(mask >> (byteIndex * 8));
		const int byteFlagsOffset = flagsOffset + byteIndex;

		for (size_t index = 0; index + 7 <= code.size(); index++)
		{
			const uint8_t opcode = code[index];
			const uint8_t modrm = code[index + 1];

			if ((opcode != 0xF7 && opcode != 0xF6) || !IsTestOperand(modrm))
				continue;

			const uint8_t mode = modrm & 0xC0;

			if (opcode == 0xF7 && mode == 0x80 && index + 10 <= code.size())
			{
				if (ReadUInt32(code, index + 2) == static_cast<uint32_t>(flagsOffset) && ReadUInt32(code, index + 6) == mask)
					return true;
			}
			else if (opcode == 0xF7 && mode == 0x40)
			{
				if (code[index + 2] == static_cast<uint8_t>(flagsOffset) && flagsOffset < 0x80 && ReadUInt32(code, index + 3) == mask)
					return true;
			}
			else if (opcode == 0xF6 && mode == 0x80)
			{
				if (ReadUInt32(code, index + 2) == static_cast<uint32_t>(byteFlagsOffset) && code[index + 6] == byteMask)
					return true;
			}
			else if (opcode == 0xF6 && mode == 0x40)
			{
				if (code[index + 2] == static_cast<uint8_t>(byteFlagsOffset) && byteFlagsOffset < 0x80 && code[index + 3] == byteMask)
					return true;
			}
		}

		return false;
	}

	uint64_t ResolveJumpThunk(const Process& process, const uint64_t function)
	{
		std::array<uint8_t, 5> jump{};
		process.Read(function, jump.data(), jump.size());

		if (jump[0] != 0xE9)
			return function;

		int32_t displacement = 0;
		std::memcpy(&displacement, jump.data() + 1, sizeof(displacement));

		return function + jump.size() + displacement;
	}
}

std::optional<int> ProcessEventDetection::FindIndex(Engine& engine)
{
	const auto& process = engine.GetProcess();
	const int flagsOffset = engine.Offsets().function.functionFlags;

	const auto object = engine.ObjectAt(0);
	if (!object || flagsOffset < 0)
		return std::nullopt;

	const auto vtable = process.Read<uint64_t>(object.Address());

	std::array<uint64_t, maximumVtableEntries> entries{};
	process.Read(vtable, entries.data(), entries.size() * sizeof(uint64_t));

	std::array<uint8_t, functionScanRange> code{};

	for (int index = 0; index < maximumVtableEntries; index++)
	{
		if (!process.IsInsideMainModule(entries[index]))
			continue;

		const auto function = ResolveJumpThunk(process, entries[index]);

		process.Read(function, code.data(), code.size());

		const std::span<const uint8_t> functionCode(code);

		if (HasFlagTest(functionCode.first(nativeCheckRange), flagsOffset, nativeFlag) && HasFlagTest(functionCode, flagsOffset, hasOutParmsFlag))
		{
			Logger::Log(LogLevel::Info, "DETECTION", "ProcessEvent is at vtable index 0x%X (RVA 0x%llX)", index, static_cast<unsigned long long>(function - process.MainModule().baseAddress));
			return index;
		}
	}

	if (const auto index = FindIndexThroughCanJump(engine); index && FunctionAt(engine, *index))
		return index;

	Logger::Log(LogLevel::Warning, "DETECTION", "Could not find the ProcessEvent vtable index. Set Engine.ProcessEventIndex in the engine config.");
	return std::nullopt;
}

std::optional<uint64_t> ProcessEventDetection::FunctionAt(Engine& engine, const int index)
{
	const auto& process = engine.GetProcess();

	const auto object = engine.ObjectAt(0);
	if (!object || index < 0 || index >= maximumVtableEntries)
		return std::nullopt;

	const auto vtable = process.Read<uint64_t>(object.Address());
	const auto entry = process.Read<uint64_t>(vtable + static_cast<uint64_t>(index) * sizeof(uint64_t));

	if (!process.IsInsideMainModule(entry))
		return std::nullopt;

	return ResolveJumpThunk(process, entry);
}
