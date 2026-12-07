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

		static const std::unordered_set<std::string> reservedNames{ "float", "int", "bool", "double", "long", "char", "TRUE", "FALSE", "try" };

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
