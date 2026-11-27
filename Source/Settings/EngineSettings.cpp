#include "Settings/EngineSettings.hpp"

#include "Common/Logger.hpp"

EngineSettings::EngineSettings()
{
}

EngineSettings::EngineVersion EngineSettings::getEngineVersion()
{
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
		EngineSettings["WITH_EDITORONLY_DATA"] = _WITH_EDITORONLY_DATA;
	return EngineSettings;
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
