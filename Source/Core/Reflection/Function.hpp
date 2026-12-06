#pragma once

#include "Core/Reflection/FieldType.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace Reflection
{
	struct Struct;

	struct FunctionParameter
	{
		FieldType type;
		std::string name;
		uint64_t propertyFlags = 0;
		int arrayDim = 0;
	};

	struct Function
	{
		Struct* owningStruct = nullptr;
		int owningVectorIndex = 0;
		uint64_t memoryAddress = 0;
		FieldType returnType;
		std::vector<FunctionParameter> parameters;
		std::string fullName;
		std::string cppName;
		std::string functionFlags;
		uint64_t binaryOffset = 0;
	};
}
