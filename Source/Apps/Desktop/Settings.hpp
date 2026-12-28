#pragma once

#include "Core/Export/ExportOptions.hpp"

#include <filesystem>
#include <string>

namespace Settings
{
	inline bool lightTheme = false;
	inline bool showAllLogLevels = false;
	inline bool mcpEnabled = false;
	inline int mcpPort = 8765;
	inline std::string memoryProvider;
	inline std::string dumpspaceUploader;
	inline bool dumpspaceUploads = false;
	inline bool dumpspaceDownloads = false;
	inline ExportOptions exportOptions;

	void Load(const std::filesystem::path& path);

	void Save();
}
