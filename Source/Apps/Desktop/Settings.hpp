#pragma once

#include <filesystem>

namespace Settings
{
	inline bool lightTheme = false;
	inline bool showAllLogLevels = false;
	inline bool mcpEnabled = false;
	inline int mcpPort = 8765;

	void Load(const std::filesystem::path& path);

	void Save();
}
