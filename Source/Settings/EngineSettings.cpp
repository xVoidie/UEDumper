#include "Settings/EngineSettings.hpp"

#include "Common/Logger.hpp"
#include "Engine/Core/EngineCore.hpp"

#if UEDUMPER_WINDOWS
#include <windows.h>
#endif

namespace
{
	std::filesystem::path executableDirectory()
	{
#if UEDUMPER_WINDOWS
		std::wstring path(MAX_PATH, L'\0');

		while (true)
		{
			const auto length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
			if (length == 0)
				return std::filesystem::current_path();

			if (length < path.size())
			{
				path.resize(length);
				return std::filesystem::path(path).parent_path();
			}

			path.resize(path.size() * 2);
		}
#else
		std::error_code error;

		const auto path = std::filesystem::read_symlink("/proc/self/exe", error);
		if (error)
			return std::filesystem::current_path();

		return path.parent_path();
#endif
	}

	nlohmann::json namePoolLayoutToJson(const EngineSettings::NamePoolLayout& layout)
	{
		return {
			{ "blocksOffset", layout.blocksOffset },
			{ "entryHeaderOffset", layout.entryHeaderOffset },
			{ "lengthShift", layout.lengthShift },
			{ "entryStride", layout.entryStride },
			{ "blockBits", layout.blockBits },
			{ "legacyNameOffset", layout.legacyNameOffset },
		};
	}

	EngineSettings::NamePoolLayout namePoolLayoutFromJson(const nlohmann::json& json)
	{
		auto layout = EngineSettings::defaultNamePoolLayout();

		layout.blocksOffset = json.value("blocksOffset", layout.blocksOffset);
		layout.entryHeaderOffset = json.value("entryHeaderOffset", layout.entryHeaderOffset);
		layout.lengthShift = json.value("lengthShift", layout.lengthShift);
		layout.entryStride = json.value("entryStride", layout.entryStride);
		layout.blockBits = json.value("blockBits", layout.blockBits);
		layout.legacyNameOffset = json.value("legacyNameOffset", layout.legacyNameOffset);

		return layout;
	}

	nlohmann::json objectArrayLayoutToJson(const EngineSettings::ObjectArrayLayout& layout)
	{
		return {
			{ "chunked", layout.chunked },
			{ "objectsOffset", layout.objectsOffset },
			{ "maxElementsOffset", layout.maxElementsOffset },
			{ "numElementsOffset", layout.numElementsOffset },
			{ "maxChunksOffset", layout.maxChunksOffset },
			{ "numChunksOffset", layout.numChunksOffset },
			{ "elementsPerChunk", layout.elementsPerChunk },
			{ "itemStride", layout.itemStride },
			{ "objectPointerOffset", layout.objectPointerOffset },
			{ "packedItems", layout.packedItems },
		};
	}

	EngineSettings::ObjectArrayLayout objectArrayLayoutFromJson(const nlohmann::json& json)
	{
		auto layout = EngineSettings::defaultObjectArrayLayout();

		layout.chunked = json.value("chunked", layout.chunked);
		layout.objectsOffset = json.value("objectsOffset", layout.objectsOffset);
		layout.maxElementsOffset = json.value("maxElementsOffset", layout.maxElementsOffset);
		layout.numElementsOffset = json.value("numElementsOffset", layout.numElementsOffset);
		layout.maxChunksOffset = json.value("maxChunksOffset", layout.maxChunksOffset);
		layout.numChunksOffset = json.value("numChunksOffset", layout.numChunksOffset);
		layout.elementsPerChunk = json.value("elementsPerChunk", layout.elementsPerChunk);
		layout.itemStride = json.value("itemStride", layout.itemStride);
		layout.objectPointerOffset = json.value("objectPointerOffset", layout.objectPointerOffset);
		layout.packedItems = json.value("packedItems", layout.packedItems);

		return layout;
	}
}

EngineSettings::EngineSettings()
{
}

EngineSettings::EngineVersion EngineSettings::getEngineVersion()
{
	if (_UE_VERSION < 0 || _UE_VERSION >= static_cast<int>(std::size(UEVersionNames)))
		return { _UE_VERSION, "Not set" };

	return { _UE_VERSION, UEVersionNames[_UE_VERSION] };
}

std::string EngineSettings::getDumperVersion()
{
	return DumperVersionNames[DUMPER_VERSION];
}

bool EngineSettings::setProjectName(const std::string& name)
{
	const auto path = std::filesystem::current_path() / name;

	workingDir = path;
	projectName = name;

	if (create_directories(path))
		return true;

	std::filesystem::directory_iterator it(workingDir);
	if (begin(it) == end(it))
		return true;

	return false;
}

std::filesystem::path EngineSettings::getWorkingDirectory()
{
	return workingDir;
}

void EngineSettings::setWorkingDirectory(const std::filesystem::path& dir)
{
	workingDir = dir;
}

void EngineSettings::setTargetApplicationName(const std::string& name)
{
	targetApplicationName = name;
}

std::string EngineSettings::getProjectName()
{
	return projectName;
}

std::string EngineSettings::getTargetApplicationName()
{
	return targetApplicationName;
}

void EngineSettings::setLiveEditor(bool enabled)
{
	bAllowLiveEditor = enabled;
}

bool EngineSettings::liveEditorEnabled()
{
	return bAllowLiveEditor;
}

nlohmann::json EngineSettings::toJson()
{
	nlohmann::json EngineSettings;
	EngineSettings["projectName"] = getProjectName();
	EngineSettings["workingDir"] = getWorkingDirectory();
	EngineSettings["targetApplicationName"] = getTargetApplicationName();

	EngineSettings["DUMPER_VERSION"] = DUMPER_VERSION;
	EngineSettings["UE_VERSION"] = _UE_VERSION;
	EngineSettings["USE_FNAME_ENCRYPTION"] = _USE_FNAME_ENCRYPTION;
	EngineSettings["WITH_CASE_PRESERVING_NAME"] = _WITH_CASE_PRESERVING_NAME;
	EngineSettings["BREAK_IF_INVALID_NAME"] = _BREAK_IF_INVALID_NAME;

	if (_UE_VERSION < UE_4_23)
		EngineSettings["GNAMES_POOL_OFFSET"] = _GNAMES_POOL_OFFSET;
	if (_UE_VERSION > UE_5_00)
		EngineSettings["UE_FNAME_OUTLINE_NUMBER"] = _UE_FNAME_OUTLINE_NUMBER;

	if (_UE_VERSION == UE_4_25)
		EngineSettings["USE_LOWERCASE_STRUCT"] = _USE_LOWERCASE_STRUCT;

	EngineSettings["UE_BLUEPRINT_EVENTGRAPH_FASTCALLS"] = _UE_BLUEPRINT_EVENTGRAPH_FASTCALLS;

	if (_UE_VERSION >= UE_5_00)
		EngineSettings["WITH_LIVE_CODING"] = _WITH_LIVE_CODING;

	if (_UE_VERSION >= UE_4_22)
		EngineSettings["USTRUCT_FAST_ISCHILDOF_IMPL"] = _USTRUCT_FAST_ISCHILDOF_IMPL;

	if (_UE_VERSION >= UE_4_25)
	{
		EngineSettings["WITH_EDITORONLY_DATA"] = _WITH_EDITORONLY_DATA;
		EngineSettings["STATS"] = _STATS;
	}

	EngineSettings["NAME_POOL_LAYOUT"] = namePoolLayoutToJson(_NAME_POOL_LAYOUT);
	EngineSettings["OBJECT_ARRAY_LAYOUT"] = objectArrayLayoutToJson(_OBJECT_ARRAY_LAYOUT);

	return EngineSettings;
}

nlohmann::json EngineSettings::engineToJson()
{
	nlohmann::json engine;
	engine["UE_VERSION"] = _UE_VERSION;
	engine["USE_FNAME_ENCRYPTION"] = _USE_FNAME_ENCRYPTION;
	engine["WITH_CASE_PRESERVING_NAME"] = _WITH_CASE_PRESERVING_NAME;
	engine["BREAK_IF_INVALID_NAME"] = _BREAK_IF_INVALID_NAME;
	engine["GNAMES_POOL_OFFSET"] = _GNAMES_POOL_OFFSET;
	engine["UE_FNAME_OUTLINE_NUMBER"] = _UE_FNAME_OUTLINE_NUMBER;
	engine["USE_LOWERCASE_STRUCT"] = _USE_LOWERCASE_STRUCT;
	engine["UE_BLUEPRINT_EVENTGRAPH_FASTCALLS"] = _UE_BLUEPRINT_EVENTGRAPH_FASTCALLS;
	engine["WITH_LIVE_CODING"] = _WITH_LIVE_CODING;
	engine["USTRUCT_FAST_ISCHILDOF_IMPL"] = _USTRUCT_FAST_ISCHILDOF_IMPL;
	engine["WITH_EDITORONLY_DATA"] = _WITH_EDITORONLY_DATA;
	engine["STATS"] = _STATS;
	engine["AUTO_DETECT_NAME_LAYOUT"] = _AUTO_DETECT_NAME_LAYOUT;
	engine["AUTO_DETECT_OBJECT_LAYOUT"] = _AUTO_DETECT_OBJECT_LAYOUT;
	engine["NAME_POOL_LAYOUT"] = namePoolLayoutToJson(_NAME_POOL_LAYOUT);
	engine["OBJECT_ARRAY_LAYOUT"] = objectArrayLayoutToJson(_OBJECT_ARRAY_LAYOUT);

	return engine;
}

void EngineSettings::engineFromJson(const nlohmann::json& json)
{
	_UE_VERSION = json.value("UE_VERSION", _UE_VERSION);
	_USE_FNAME_ENCRYPTION = json.value("USE_FNAME_ENCRYPTION", _USE_FNAME_ENCRYPTION);
	_WITH_CASE_PRESERVING_NAME = json.value("WITH_CASE_PRESERVING_NAME", _WITH_CASE_PRESERVING_NAME);
	_BREAK_IF_INVALID_NAME = json.value("BREAK_IF_INVALID_NAME", _BREAK_IF_INVALID_NAME);
	_GNAMES_POOL_OFFSET = json.value("GNAMES_POOL_OFFSET", _GNAMES_POOL_OFFSET);
	_UE_FNAME_OUTLINE_NUMBER = json.value("UE_FNAME_OUTLINE_NUMBER", _UE_FNAME_OUTLINE_NUMBER);
	_USE_LOWERCASE_STRUCT = json.value("USE_LOWERCASE_STRUCT", _USE_LOWERCASE_STRUCT);
	_UE_BLUEPRINT_EVENTGRAPH_FASTCALLS = json.value("UE_BLUEPRINT_EVENTGRAPH_FASTCALLS", _UE_BLUEPRINT_EVENTGRAPH_FASTCALLS);
	_WITH_LIVE_CODING = json.value("WITH_LIVE_CODING", _WITH_LIVE_CODING);
	_USTRUCT_FAST_ISCHILDOF_IMPL = json.value("USTRUCT_FAST_ISCHILDOF_IMPL", _USTRUCT_FAST_ISCHILDOF_IMPL);
	_WITH_EDITORONLY_DATA = json.value("WITH_EDITORONLY_DATA", _WITH_EDITORONLY_DATA);
	_STATS = json.value("STATS", _STATS);
	_AUTO_DETECT_NAME_LAYOUT = json.value("AUTO_DETECT_NAME_LAYOUT", _AUTO_DETECT_NAME_LAYOUT);
	_AUTO_DETECT_OBJECT_LAYOUT = json.value("AUTO_DETECT_OBJECT_LAYOUT", _AUTO_DETECT_OBJECT_LAYOUT);

	_NAME_POOL_LAYOUT = json.contains("NAME_POOL_LAYOUT") ? namePoolLayoutFromJson(json["NAME_POOL_LAYOUT"]) : defaultNamePoolLayout();
	_OBJECT_ARRAY_LAYOUT = json.contains("OBJECT_ARRAY_LAYOUT") ? objectArrayLayoutFromJson(json["OBJECT_ARRAY_LAYOUT"]) : defaultObjectArrayLayout();
}

std::filesystem::path EngineSettings::getUserSettingsPath()
{
	return executableDirectory() / "UEDumperSettings.json";
}

bool EngineSettings::loadUserSettings()
{
	const auto path = getUserSettingsPath();
	if (!std::filesystem::exists(path))
		return false;

	std::ifstream file(path);

	const auto json = nlohmann::json::parse(file, nullptr, false);
	if (json.is_discarded() || !json.is_object())
	{
		Logger::log(LogLevel::Warning, "ENGINESETTINGS", "Ignoring invalid settings file %s", path.string().c_str());
		return false;
	}

	try
	{
		if (json.contains("engine"))
			engineFromJson(json["engine"]);

		if (json.contains("offsets") && json["offsets"].is_array())
		{
			auto offsets = EngineCore::getOffsets();

			for (const auto& savedOffset : json["offsets"])
			{
				const auto offset = Offset::fromJson(savedOffset);

				const auto existing = std::ranges::find(offsets, offset.name, &Offset::name);
				if (existing != offsets.end())
					*existing = offset;
				else
					offsets.push_back(offset);
			}

			EngineCore::replaceOffsets(offsets);
		}
	}
	catch (const nlohmann::json::exception& exception)
	{
		Logger::log(LogLevel::Warning, "ENGINESETTINGS", "Ignoring broken settings in %s: %s", path.string().c_str(), exception.what());
		return false;
	}

	Logger::log(LogLevel::Info, "ENGINESETTINGS", "Loaded settings from %s", path.string().c_str());
	return true;
}

bool EngineSettings::saveUserSettings()
{
	nlohmann::json json;
	json["engine"] = engineToJson();

	nlohmann::json offsets = nlohmann::json::array();
	for (const auto& offset : EngineCore::getOffsets())
		offsets.push_back(offset.toJson());

	json["offsets"] = offsets;

	const auto path = getUserSettingsPath();

	std::ofstream file(path);
	if (!file)
	{
		Logger::log(LogLevel::Error, "ENGINESETTINGS", "Could not write settings to %s", path.string().c_str());
		return false;
	}

	file << json.dump(4);

	return true;
}

EngineSettings::NamePoolLayout EngineSettings::defaultNamePoolLayout()
{
	NamePoolLayout layout;
	layout.legacyNameOffset = _UE_VERSION == UE_4_22 ? 0xC : 0x10;

	if (_WITH_CASE_PRESERVING_NAME)
	{
		layout.entryHeaderOffset = 4;
		layout.lengthShift = 1;
		layout.entryStride = 4;
	}

	return layout;
}

EngineSettings::ObjectArrayLayout EngineSettings::defaultObjectArrayLayout()
{
	ObjectArrayLayout layout;

	if (_UE_VERSION < UE_4_20)
	{
		layout.chunked = false;
		layout.maxElementsOffset = 0x8;
		layout.numElementsOffset = 0xC;
	}

	layout.elementsPerChunk = _UE_VERSION == UE_4_20 ? 65 * 1024 : 64 * 1024;
	layout.itemStride = _UE_VERSION >= UE_4_25 && _STATS ? 32 : 24;

	return layout;
}

bool EngineSettings::loadJson(const nlohmann::json& json)
{
	if (!json.contains("DUMPER_VERSION"))
	{
		Logger::log(LogLevel::Error, "ENGINESETTINGS", "The save file was generated with an older "
		                                               "version of the dumper and is not compatible with this version.");
		return false;
	}
	const int ver = json["DUMPER_VERSION"];
	if (ver != DUMPER_VERSION)
	{
		Logger::log(LogLevel::Error, "ENGINESETTINGS", "The save file was generated with an older "
		                                               "version of the dumper.");
		Logger::log(LogLevel::Error, "ENGINESETTINGS", "File has version %d but dumper has version %d.", ver, DUMPER_VERSION);
		return false;
	}

	if (!json.contains("UE_VERSION") ||
	    !json.contains("USE_FNAME_ENCRYPTION") ||
	    !json.contains("WITH_CASE_PRESERVING_NAME") ||
	    !json.contains("USE_FNAME_ENCRYPTION") ||
	    !json.contains("BREAK_IF_INVALID_NAME") ||
	    !json.contains("UE_BLUEPRINT_EVENTGRAPH_FASTCALLS"))

	{
		Logger::log(LogLevel::Error, "ENGINESETTINGS", "This project is missing special json settings and is corrupted.");
		return false;
	}

	_UE_VERSION = json["UE_VERSION"];
	Logger::log(LogLevel::Error, "ENGINESETTINGS", "This project uses %s.", getEngineVersion().name.c_str());

	_USE_FNAME_ENCRYPTION = json["USE_FNAME_ENCRYPTION"];
	_WITH_CASE_PRESERVING_NAME = json["WITH_CASE_PRESERVING_NAME"];
	_BREAK_IF_INVALID_NAME = json["BREAK_IF_INVALID_NAME"];
	_UE_BLUEPRINT_EVENTGRAPH_FASTCALLS = json["UE_BLUEPRINT_EVENTGRAPH_FASTCALLS"];

#define checkMacro(condition, name, save)                                                             \
	if (condition)                                                                                    \
	{                                                                                                 \
		if (!json.contains(name))                                                                     \
		{                                                                                             \
			Logger::log(LogLevel::Error, "ENGINESETTINGS", "Project is missing the %s macro!", name); \
			return false;                                                                             \
		}                                                                                             \
		save = json[name];                                                                            \
	}

	checkMacro(_UE_VERSION < UE_4_23, "GNAMES_POOL_OFFSET", _GNAMES_POOL_OFFSET);

	checkMacro(_UE_VERSION > UE_5_00, "UE_FNAME_OUTLINE_NUMBER", _UE_FNAME_OUTLINE_NUMBER);

	checkMacro(_UE_VERSION == UE_4_25, "USE_LOWERCASE_STRUCT", _USE_LOWERCASE_STRUCT);

	checkMacro(_UE_VERSION >= UE_5_00, "WITH_LIVE_CODING", _WITH_LIVE_CODING);

	checkMacro(_UE_VERSION >= UE_4_22, "USTRUCT_FAST_ISCHILDOF_IMPL", _USTRUCT_FAST_ISCHILDOF_IMPL);

	checkMacro(_UE_VERSION >= UE_4_25, "WITH_EDITORONLY_DATA", _WITH_EDITORONLY_DATA);

	_STATS = json.value("STATS", 0);

	_NAME_POOL_LAYOUT = json.contains("NAME_POOL_LAYOUT") ? namePoolLayoutFromJson(json["NAME_POOL_LAYOUT"]) : defaultNamePoolLayout();
	_OBJECT_ARRAY_LAYOUT = json.contains("OBJECT_ARRAY_LAYOUT") ? objectArrayLayoutFromJson(json["OBJECT_ARRAY_LAYOUT"]) : defaultObjectArrayLayout();

	projectName = json["projectName"];

	workingDir = json.value("workingDir", std::filesystem::path());
	if (workingDir.empty())
	{
		Logger::log(LogLevel::Error, "ENGINESETTINGS", "WorkingDir is missing!");
		return false;
	}

	targetApplicationName = json["targetApplicationName"];

	return true;
}
