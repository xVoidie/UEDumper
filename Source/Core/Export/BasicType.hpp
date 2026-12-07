#pragma once

#include "Core/Engine/EngineConfig.hpp"

#include <string>
#include <vector>

namespace BasicType
{
	struct DefinedStruct
	{
		std::string name;
		std::string definition;
	};

	[[nodiscard]] std::vector<DefinedStruct> Definitions(const EngineConfig& config, bool withRuntime);
}
