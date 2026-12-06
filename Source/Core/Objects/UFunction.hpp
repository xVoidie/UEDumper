#pragma once

#include "Core/Objects/UStruct.hpp"

class UFunction : public UStruct
{
public:
	using UStruct::UStruct;

	[[nodiscard]] uint32_t FunctionFlags() const
	{
		return ReadMember<uint32_t>(engine->Offsets().function.functionFlags);
	}

	[[nodiscard]] uint8_t NumParms() const { return ReadMember<uint8_t>(engine->Offsets().function.numParms); }

	[[nodiscard]] uint16_t ParmsSize() const { return ReadMember<uint16_t>(engine->Offsets().function.parmsSize); }

	[[nodiscard]] uint16_t ReturnValueOffset() const
	{
		return ReadMember<uint16_t>(engine->Offsets().function.returnValueOffset);
	}

	[[nodiscard]] uint64_t NativeFunction() const { return ReadPointer(engine->Offsets().function.func); }
};
