#pragma once

namespace Reflection
{
	struct Struct;
	struct Enum;
	struct Function;

	enum class TypeKind
	{
		Struct,
		Class,
		Enum,
		Function,
	};

	struct TypeInfo
	{
		TypeKind kind = TypeKind::Struct;
		Struct* structure = nullptr;
		Enum* enumeration = nullptr;
		Function* function = nullptr;
	};
}
