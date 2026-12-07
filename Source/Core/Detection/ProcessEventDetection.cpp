#include "Core/Detection/ProcessEventDetection.hpp"

#include "Core/Base/Logger.hpp"
#include "Core/Engine/Engine.hpp"
#include "Core/Objects/UObject.hpp"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <span>

namespace
{
	constexpr int maximumVtableEntries = 512;
	constexpr size_t nativeCheckRange = 0x400;
	constexpr size_t functionScanRange = 0xF00;
	constexpr uint32_t nativeFlag = 0x400;
	constexpr uint32_t hasOutParmsFlag = 0x400000;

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
