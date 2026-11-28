#pragma once

#include "Common/Common.hpp"

#include "Config/UEDefinitions.hpp"

struct NamePoolLayout
{
	int blocksOffset = 0x10;
	int entryHeaderOffset = 0;
	int lengthShift = 6;
	int entryStride = 2;
	int blockBits = 16;
	int legacyNameOffset = 0x10;
};

struct ObjectArrayLayout
{
	bool chunked = true;
	int objectsOffset = 0;
	int maxElementsOffset = 0x10;
	int numElementsOffset = 0x14;
	int maxChunksOffset = 0x18;
	int numChunksOffset = 0x1C;
	int elementsPerChunk = 0x10000;
	int itemStride = 24;
	int objectPointerOffset = 0;
	bool packedItems = false;
};

class EngineSettings
{
public:
	struct EngineVersion
	{
		int version;
		std::string name;
	};

	static const inline char* UEVersionNames[] = {
		"Unreal Engine 4.19",
		"Unreal Engine 4.20",
		"Unreal Engine 4.21",
		"Unreal Engine 4.22",
		"Unreal Engine 4.23",
		"Unreal Engine 4.24",
		"Unreal Engine 4.25",
		"Unreal Engine 4.26",
		"Unreal Engine 4.27",
		"Unreal Engine 5.0",
		"Unreal Engine 5.1",
		"Unreal Engine 5.2",
		"Unreal Engine 5.3",
		"Unreal Engine 5.4",
		"Unreal Engine 5.5",
		"Unreal Engine 5.6",
		"Unreal Engine 5.7"
	};

	static const inline char* DumperVersionNames[] = {
		"Version 1.1 BETA",
		"Version 1.1 Release",
		"Version 1.2 BETA",
		"Version 1.2 Release",
		"Version 1.3 BETA",
		"Version 1.3 Release",
		"Version 1.4 BETA",
		"Version 1.4 Release",
		"Version 1.5 BETA",
		"Version 1.5 Release",
		"Version 1.6 BETA",
		"Version 1.6 Release",
		"Version 1.7 BETA",
		"Version 1.7 Release",
		"Version 1.8 BETA",
		"Version 1.8 Release",
		"Version 1.9 BETA",
		"Version 1.9 Release",
		"Version 1.10 BETA",
		"Version 1.10 Release",
		"Version 1.11 BETA",
		"Version 1.11 Release",
	};

	using NamePoolLayout = ::NamePoolLayout;

	using ObjectArrayLayout = ::ObjectArrayLayout;

private:
	static inline bool bAllowLiveEditor = true;

	static inline std::string projectName = "";

	static inline std::string targetApplicationName = "";

	static inline std::filesystem::path workingDir;

public:
	EngineSettings();

	static EngineVersion getEngineVersion();

	static std::string getDumperVersion();

	static bool setProjectName(const std::string& name);

	static std::filesystem::path getWorkingDirectory();

	static void setWorkingDirectory(const std::filesystem::path& dir);

	static void setTargetApplicationName(const std::string& name);

	static std::string getProjectName();

	static std::string getTargetApplicationName();

	static void setLiveEditor(bool enabled);

	static bool liveEditorEnabled();

	static nlohmann::json toJson();

	static bool loadJson(const nlohmann::json& json);

	static nlohmann::json engineToJson();

	static void engineFromJson(const nlohmann::json& json);

	static std::filesystem::path getUserSettingsPath();

	static bool loadUserSettings();

	static bool saveUserSettings();

	static NamePoolLayout defaultNamePoolLayout();

	static ObjectArrayLayout defaultObjectArrayLayout();

	static inline int _UE_VERSION = 0;
	static inline int _USE_FNAME_ENCRYPTION = 0;
	static inline int _WITH_CASE_PRESERVING_NAME = 0;
	static inline int _BREAK_IF_INVALID_NAME = 0;
	static inline int _GNAMES_POOL_OFFSET = 0;
	static inline int _UE_FNAME_OUTLINE_NUMBER = 0;
	static inline int _USE_LOWERCASE_STRUCT = 0;
	static inline int _UE_BLUEPRINT_EVENTGRAPH_FASTCALLS = 0;
	static inline int _WITH_LIVE_CODING = 0;
	static inline int _USTRUCT_FAST_ISCHILDOF_IMPL = 0;
	static inline int _WITH_EDITORONLY_DATA = 0;
	static inline int _STATS = 0;

	static inline NamePoolLayout _NAME_POOL_LAYOUT{};
	static inline ObjectArrayLayout _OBJECT_ARRAY_LAYOUT{};
	static inline bool _AUTO_DETECT_NAME_LAYOUT = true;
	static inline bool _AUTO_DETECT_OBJECT_LAYOUT = true;

	static inline int _FNAME_CHECK = 1;

	static void loadMacros()
	{
		_UE_VERSION = UE_VERSION;

		_USE_FNAME_ENCRYPTION = USE_FNAME_ENCRYPTION;
		_WITH_CASE_PRESERVING_NAME = WITH_CASE_PRESERVING_NAME;
		_BREAK_IF_INVALID_NAME = BREAK_IF_INVALID_NAME;
		_GNAMES_POOL_OFFSET = GNAMES_POOL_OFFSET;
		_UE_FNAME_OUTLINE_NUMBER = UE_FNAME_OUTLINE_NUMBER;
		_USE_LOWERCASE_STRUCT = USE_LOWERCASE_STRUCT;
		_UE_BLUEPRINT_EVENTGRAPH_FASTCALLS = UE_BLUEPRINT_EVENTGRAPH_FASTCALLS;
		_WITH_LIVE_CODING = WITH_LIVE_CODING;
		_USTRUCT_FAST_ISCHILDOF_IMPL = USTRUCT_FAST_ISCHILDOF_IMPL;
		_WITH_EDITORONLY_DATA = WITH_EDITORONLY_DATA;
		_STATS = STATS;

		_NAME_POOL_LAYOUT = defaultNamePoolLayout();
		_OBJECT_ARRAY_LAYOUT = defaultObjectArrayLayout();
	}
};
