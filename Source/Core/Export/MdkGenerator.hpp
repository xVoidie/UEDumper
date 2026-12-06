#pragma once

#include "Core/Dump/DumpProgress.hpp"
#include "Core/Engine/EngineConfig.hpp"
#include "Core/Reflection/Database.hpp"

#include <cstdint>
#include <filesystem>
#include <string>

namespace MdkGenerator
{
	struct TestTarget
	{
		std::string processName;
		uint64_t gWorldRva = 0;
	};

	bool Generate(const Reflection::Database& database, const EngineConfig& config, const std::filesystem::path& outputDirectory, const TestTarget& testTarget, DumpProgress& progress);
}
