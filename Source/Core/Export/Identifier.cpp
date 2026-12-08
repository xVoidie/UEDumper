#include "Core/Export/Identifier.hpp"

#include <cctype>
#include <unordered_set>

namespace Identifier
{
	std::string Sanitize(const std::string& name, const bool allowBrackets)
	{
		std::string result;
		result.reserve(name.size());

		for (const char character : name)
		{
			if (character == ' ')
				continue;

			const bool isPlain = static_cast<int>(character) >= 0 && std::isalnum(static_cast<unsigned char>(character));
			if (isPlain || (allowBrackets && (character == '[' || character == ']')))
				result += character;
			else
				result += '_';
		}

		static const std::unordered_set<std::string> reservedNames{
			"alignas",
			"alignof",
			"and",
			"and_eq",
			"asm",
			"auto",
			"bitand",
			"bitor",
			"bool",
			"break",
			"case",
			"catch",
			"char",
			"char8_t",
			"char16_t",
			"char32_t",
			"class",
			"compl",
			"concept",
			"const",
			"consteval",
			"constexpr",
			"constinit",
			"const_cast",
			"continue",
			"co_await",
			"co_return",
			"co_yield",
			"decltype",
			"default",
			"delete",
			"do",
			"double",
			"dynamic_cast",
			"else",
			"enum",
			"explicit",
			"export",
			"extern",
			"false",
			"float",
			"for",
			"friend",
			"goto",
			"if",
			"inline",
			"int",
			"long",
			"mutable",
			"namespace",
			"new",
			"noexcept",
			"not",
			"not_eq",
			"nullptr",
			"operator",
			"or",
			"or_eq",
			"private",
			"protected",
			"public",
			"register",
			"reinterpret_cast",
			"requires",
			"return",
			"short",
			"signed",
			"sizeof",
			"static",
			"static_assert",
			"static_cast",
			"struct",
			"switch",
			"template",
			"this",
			"thread_local",
			"throw",
			"true",
			"try",
			"typedef",
			"typeid",
			"typename",
			"union",
			"unsigned",
			"using",
			"virtual",
			"void",
			"volatile",
			"wchar_t",
			"while",
			"xor",
			"xor_eq",
			"TRUE",
			"FALSE",
			"NULL",
		};

		if (!result.empty() && std::isdigit(static_cast<unsigned char>(result[0])))
			result.insert(0, 1, '_');
		if (reservedNames.contains(result))
			result += '0';

		return result;
	}

	std::string EnumValue(const std::string_view type, const int64_t value)
	{
		const int bits = type.ends_with("8_t") ? 8 : type.ends_with("16_t") ? 16
		                                         : type.ends_with("32_t")   ? 32
		                                                                    : 64;
		const int unusedBits = 64 - bits;

		if (type.starts_with("u"))
		{
			const uint64_t unsignedValue = static_cast<uint64_t>(value) << unusedBits >> unusedBits;
			const bool needsSuffix = unsignedValue > static_cast<uint64_t>(INT64_MAX);

			return std::to_string(unsignedValue) + (needsSuffix ? "ull" : "");
		}

		const int64_t signedValue = static_cast<int64_t>(static_cast<uint64_t>(value) << unusedBits) >> unusedBits;

		if (signedValue == INT64_MIN)
			return "(-9223372036854775807ll - 1)";

		return std::to_string(signedValue);
	}
}
