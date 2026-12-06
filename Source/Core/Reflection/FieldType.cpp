#include "Core/Reflection/FieldType.hpp"

#include "Core/Reflection/BasicTypes.hpp"

#include <cctype>

namespace Reflection
{
	FieldType::FieldType(const bool clickable, const PropertyKind kind, std::string name, std::vector<FieldType> subTypes) : clickable(clickable), kind(kind), name(std::move(name)), subTypes(std::move(subTypes))
	{
	}

	char FieldType::TypeShort() const
	{
		if (!clickable)
			return 'D';

		if (name.starts_with('U') || name.starts_with('A'))
			return 'C';

		if (name.starts_with('E'))
			return 'E';

		return 'S';
	}

	bool FieldType::IsPointer() const
	{
		return (kind == PropertyKind::ObjectProperty || kind == PropertyKind::ClassProperty) && clickable;
	}

	std::string FieldType::ToCpp(const bool addTypePrefix) const
	{
		const size_t pointerSuffixStart = name.find_last_not_of('*') + 1;

		std::string typeText = MakeValidIdentifier(name.substr(0, pointerSuffixStart)) + name.substr(pointerSuffixStart);

		if (addTypePrefix && (kind == PropertyKind::ObjectProperty || kind == PropertyKind::ClassProperty) && info)
			typeText = (info->kind == TypeKind::Class ? "class " : "struct ") + typeText;

		if (subTypes.empty())
		{
			if (IsPointer())
				typeText += '*';

			return typeText;
		}

		typeText += '<';

		for (size_t index = 0; index < subTypes.size(); index++)
		{
			if (index > 0)
				typeText += ", ";

			typeText += subTypes[index].ToCpp(addTypePrefix);
		}

		typeText += '>';

		return typeText;
	}

	std::string MakeValidIdentifier(const std::string& name)
	{
		if (BasicTypes::Size(name) != -1)
			return name;

		std::string identifier;
		identifier.reserve(name.size());

		for (const char character : name)
			identifier += character < 0 || !std::isalnum(static_cast<unsigned char>(character)) ? '_' : character;

		return identifier;
	}
}
