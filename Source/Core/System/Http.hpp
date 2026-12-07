#pragma once

#include <expected>
#include <string>

namespace Http
{
	[[nodiscard]] std::expected<std::string, std::string> Get(const std::string& url);
}
