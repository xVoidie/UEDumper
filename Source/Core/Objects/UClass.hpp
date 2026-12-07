#pragma once

#include "Core/Objects/UStruct.hpp"

#include <cstdint>

class UClass : public UStruct
{
public:
	using UStruct::UStruct;

	[[nodiscard]] uint32_t ClassFlags() const;

	[[nodiscard]] uint64_t CastFlags() const;

	[[nodiscard]] UClass ClassWithin() const;

	[[nodiscard]] UObject DefaultObject() const;
};
