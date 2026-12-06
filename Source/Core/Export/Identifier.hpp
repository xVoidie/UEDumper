#pragma once

#include <string>

namespace Identifier
{
	[[nodiscard]] std::string Sanitize(const std::string& name, bool allowBrackets = false);
}
