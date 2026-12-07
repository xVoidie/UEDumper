#pragma once

#include "Core/Dump/DumpProgress.hpp"
#include "Core/Engine/EngineConfig.hpp"
#include "Core/Reflection/Database.hpp"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace MdkGenerator
{
	struct DecryptionCode
	{
		std::string source;
		std::vector<std::string> hooks;
	};

	struct TestTarget
	{
		std::string processName;
		uint64_t gWorldRva = 0;
		uint64_t gObjectsRva = 0;
		uint64_t gNamesRva = 0;
		DecryptionCode decryption;
	};

	[[nodiscard]] std::string HookFunctionName(std::string_view hookName);

	bool Generate(const Reflection::Database& database, const EngineConfig& config, const std::filesystem::path& outputDirectory, const TestTarget& testTarget, DumpProgress& progress);
}
