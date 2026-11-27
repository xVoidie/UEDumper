#pragma once

#include "Common/Common.hpp"
#include "Engine/Core/EngineStructs.hpp"

#include <string>
#include <vector>

namespace Reflection
{
	enum class AlignmentRule
	{
		Unknown,
		Four,
		Eight,
		ElementSize
	};

	enum class StructLayoutMode
	{
		ReflectedFields,
		IncludePadding
	};

	[[nodiscard]] int resolveAlignment(AlignmentRule rule, int elementSize);

	[[nodiscard]] AlignmentRule alignmentRule(PropertyType propertyType);

	[[nodiscard]] EngineStructs::Struct* findStruct(const std::string& cppName);

	[[nodiscard]] EngineStructs::Enum* findEnum(const std::string& cppName);

	[[nodiscard]] int typeSize(const fieldType& type);

	[[nodiscard]] int typeAlignment(const fieldType& type);

	[[nodiscard]] int memberElementSize(const EngineStructs::Member& member);

	[[nodiscard]] int memberStorageSize(const EngineStructs::Member& member);

	[[nodiscard]] const EngineStructs::Member* findMember(const EngineStructs::Struct* struc, const std::string& memberName);

	[[nodiscard]] int getMemberOffset(const std::string& structName, const std::string& memberName);

	[[nodiscard]] std::vector<EngineStructs::Member> buildStructLayout(const EngineStructs::Struct* struc, StructLayoutMode layoutMode);
}
