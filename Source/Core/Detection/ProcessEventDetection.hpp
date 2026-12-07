#pragma once

#include <optional>

class Engine;

namespace ProcessEventDetection
{
	[[nodiscard]] std::optional<int> FindIndex(Engine& engine);
}
