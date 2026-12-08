#pragma once

#include <filesystem>
#include <string>

namespace Settings
{
	inline bool lightTheme = false;
	inline bool showAllLogLevels = false;
	inline bool mcpEnabled = false;
	inline int mcpPort = 8765;
	inline std::string memoryProvider;

	void Load(const std::filesystem::path& path);

	void Save();
}
