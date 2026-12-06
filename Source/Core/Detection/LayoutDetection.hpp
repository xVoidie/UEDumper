#pragma once

#include "Core/Engine/EngineConfig.hpp"
#include "Core/System/Process.hpp"

#include <cstdint>
#include <string>

namespace LayoutDetection
{
	std::string Run(const Process& process, uint64_t gNames, uint64_t gObjects, EngineConfig& config);
}
