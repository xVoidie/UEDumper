#pragma once

#include "Common/Common.hpp"

#include <string>
#include <filesystem>

namespace Dumpspace
{

	void AddOffset(const std::string& string, uint64_t offset);

	void AddClass(const nlohmann::json& json);
	void AddFunction(const nlohmann::json& json);

	void AddStruct(const nlohmann::json& json);
	void AddEnum(const nlohmann::json& json);

	void Dump(std::filesystem::path directory);

	void Generate(int& progressDone, int& totalProgress);
}
