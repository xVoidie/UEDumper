#pragma once

#include "Core/Engine/EngineConfig.hpp"
#include "Core/NamePool/NamePool.hpp"
#include "Core/Reflection/Database.hpp"

#include <cstdint>
#include <expected>
#include <filesystem>
#include <string>
#include <unordered_map>

namespace ProjectFile
{
	struct LoadedProject
	{
		EngineConfig config;
		std::unordered_map<uint32_t, std::string> names;
	};

	[[nodiscard]] bool Save(const std::filesystem::path& path, const EngineConfig& config, const Reflection::Database& database, const NamePool& names);

	[[nodiscard]] std::expected<LoadedProject, std::string> Load(const std::filesystem::path& path, Reflection::Database& database);
}
