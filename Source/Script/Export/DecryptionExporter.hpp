#pragma once

#include "Core/Engine/EngineConfig.hpp"
#include "Core/Export/MdkGenerator.hpp"

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace DecryptionExporter
{
	[[nodiscard]] std::expected<MdkGenerator::DecryptionCode, std::string> Translate(std::string_view source, const std::vector<std::string>& memberHookNames);

	[[nodiscard]] std::expected<MdkGenerator::DecryptionCode, std::string> TranslateForConfig(const EngineConfig& config, const std::filesystem::path& configDirectory);
}
