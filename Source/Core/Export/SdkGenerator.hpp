#pragma once

#include "Core/Dump/DumpProgress.hpp"
#include "Core/Engine/EngineConfig.hpp"
#include "Core/Reflection/Database.hpp"

#include <filesystem>

namespace SdkGenerator
{
	bool Generate(const Reflection::Database& database, const EngineConfig& config, const std::filesystem::path& outputDirectory, int featureFlags, DumpProgress& progress);
}
