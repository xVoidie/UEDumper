#pragma once

#include "Core/Objects/UStruct.hpp"

#include <cstdint>

class UClass : public UStruct
{
public:
	using UStruct::UStruct;

	[[nodiscard]] uint64_t CastFlags() const;

	[[nodiscard]] UObject DefaultObject() const;
};
