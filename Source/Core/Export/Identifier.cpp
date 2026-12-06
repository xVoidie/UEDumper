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
}
