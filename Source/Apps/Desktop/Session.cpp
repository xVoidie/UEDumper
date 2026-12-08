#include "Apps/Desktop/Session.hpp"

#include "Apps/Desktop/Platform/Window.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/Workspace.hpp"
#include "Core/Base/Logger.hpp"
#include "Core/Detection/OffsetFinder.hpp"
#include "Core/Dump/PackageGenerator.hpp"
#include "Core/Project/ProjectFile.hpp"
#include "Script/DecryptionScript.hpp"

#include <format>
#include <memory>
#include <mutex>
#include <thread>

namespace
{
	EngineConfig config;
	std::filesystem::path configPath;
	Session::ConfigSource configSource = Session::ConfigSource::None;
	std::filesystem::path projectDirectory;

	std::unique_ptr<Engine> engine;
	Reflection::Database database;
	std::unordered_map<uint32_t, std::string> loadedNames;
	bool hasDump = false;
	uint64_t dumpGeneration = 0;

	DumpProgress progress;
	std::jthread worker;
	std::mutex resultMutex;
	bool jobRunning = false;
	bool jobFinished = false;
	bool jobSucceeded = false;
	std::string jobError;
	Session::JobDone jobDone;

	std::string ExecutableStem(const Process& process)
	{
		auto name = std::filesystem::path(process.Name()).stem().string();

		return name.empty() ? std::string("Game") : name;
	}

	std::string EngineVersionText()
	{
		return config.versionFound || !config.autoVersion ? "Unreal Engine " + config.VersionName() : std::string("Unreal Engine, version unknown");
	}
}

std::filesystem::path Session::ConfigDirectory()
{
	return Window::GetBaseDirectory() / "Configs";
}

std::filesystem::path Session::ConfigPathFor(const Process& process)
{
	return ConfigDirectory() / (ExecutableStem(process) + ".toml");
}

Session::ConfigSource Session::LoadConfigFor(const Process& process)
{
	configPath = ConfigPathFor(process);

	std::error_code errorCode;

	if (!std::filesystem::exists(configPath, errorCode))
	{
		config = EngineConfig::Default(EngineVersion::UE4_27);
		configSource = ConfigSource::Created;

		Logger::Log(LogLevel::Info, "CONFIG", "No engine config for %s yet, starting from the 4.27 defaults", ExecutableStem(process).c_str());
		return configSource;
	}

	auto loaded = EngineConfig::Load(configPath);

	if (!loaded)
	{
		config = EngineConfig::Default(EngineVersion::UE4_27);
		configSource = ConfigSource::Created;

		Logger::Log(LogLevel::Error, "CONFIG", "%s", loaded.error().c_str());
		return configSource;
	}

	config = std::move(*loaded);
	configSource = ConfigSource::Loaded;

	Logger::Log(LogLevel::Info, "CONFIG", "Loaded %s", configPath.string().c_str());
	return configSource;
}

Session::ConfigSource Session::GetConfigSource()
{
	return configSource;
}

const std::filesystem::path& Session::ConfigPath()
{
	return configPath;
}

EngineConfig& Session::Config()
{
	return config;
}

bool Session::SaveConfig()
{
	if (configPath.empty())
		return false;

	std::error_code errorCode;
	std::filesystem::create_directories(configPath.parent_path(), errorCode);

	if (!config.Save(configPath))
	{
		Logger::Log(LogLevel::Error, "CONFIG", "Couldn't write %s", configPath.string().c_str());
		return false;
	}

	configSource = ConfigSource::Loaded;

	Logger::Log(LogLevel::Info, "CONFIG", "Saved %s", configPath.string().c_str());
	return true;
}

bool Session::IsConfigReady()
{
	return configSource == ConfigSource::Loaded;
}

std::filesystem::path Session::ProjectsDirectory()
{
	return Window::GetBaseDirectory() / "Projects";
}

std::filesystem::path Session::ProjectDirectory()
{
	return projectDirectory;
}

void Session::SetProjectDirectory(const std::filesystem::path& directory)
{
	projectDirectory = directory;
}

Engine* Session::GetEngine()
{
	return engine.get();
}

Reflection::Database& Session::Database()
{
	return database;
}

const std::unordered_map<uint32_t, std::string>& Session::Names()
{
	return engine ? engine->Names().CachedNames() : loadedNames;
}

bool Session::HasDump()
{
	return hasDump;
}

uint64_t Session::DumpGeneration()
{
	return dumpGeneration;
}

void Session::RunJob(JobWork work, JobDone done)
{
	if (jobRunning)
		return;

	if (worker.joinable())
		worker.join();

	progress.done = 0;
	progress.total = 0;
	progress.phase = 0;
	progress.cancelRequested = false;

	jobRunning = true;
	jobFinished = false;
	jobDone = std::move(done);

	worker = std::jthread(
	    [work = std::move(work)]
	    {
		    std::string error;
		    const bool succeeded = work(progress, error);

		    {
			    const std::scoped_lock lock(resultMutex);
			    jobSucceeded = succeeded;
			    jobError = std::move(error);
			    jobFinished = true;
		    }

		    Window::Wake();
	    });
}

bool Session::IsBusy()
{
	return jobRunning;
}

const DumpProgress& Session::Progress()
{
	return progress;
}

void Session::CancelJob()
{
	progress.cancelRequested = true;
}

void Session::Update()
{
	if (!jobRunning)
		return;

	bool succeeded = false;
	std::string error;

	{
		const std::scoped_lock lock(resultMutex);

		if (!jobFinished)
			return;

		succeeded = jobSucceeded;
		error = std::move(jobError);
	}

	worker.join();
	jobRunning = false;

	auto done = std::move(jobDone);
	jobDone = {};

	if (done)
		done(succeeded, error);
}

bool Session::CreateEngine(DumpProgress& jobProgress, std::string& error)
{
	jobProgress.BeginPhase(0, 1);

	if (!State::process)
	{
		error = "No process is attached.";
		return false;
	}

	engine.reset();
	database.Clear();
	loadedNames.clear();
	hasDump = false;
	dumpGeneration++;

	auto decryption = DecryptionScript::Load(config, ConfigDirectory(), []() -> const Process*
	                                         { return State::process ? &*State::process : nullptr; });
	if (!decryption)
	{
		error = decryption.error();
		return false;
	}

	auto created = Engine::Create(*State::process, config, std::move(*decryption));

	if (!created)
	{
		error = created.error();
		return false;
	}

	engine = std::move(*created);

	if (!engine->FoundOffsets().empty())
	{
		for (const auto& found : engine->FoundOffsets())
			OffsetFinder::Apply(config, found);

		SaveConfig();
	}

	config = engine->Config();

	jobProgress.Finish();
	return true;
}

bool Session::GeneratePackages(DumpProgress& jobProgress, std::string& error)
{
	if (!engine)
	{
		error = "The engine isn't set up.";
		return false;
	}

	if (!PackageGenerator::Generate(*engine, database, jobProgress))
	{
		error = jobProgress.IsCancelled() ? "The dump was cancelled." : "Generating the packages failed. The log has the details.";
		return false;
	}

	hasDump = true;
	return true;
}

bool Session::SaveProject(const std::filesystem::path& path, std::string& error)
{
	if (!hasDump)
	{
		error = "There is nothing to save yet.";
		return false;
	}

	std::error_code errorCode;
	std::filesystem::create_directories(path.parent_path(), errorCode);

	auto projectConfig = config;

	if (engine)
		projectConfig.processEventIndex = engine->ProcessEventIndex();

	if (!ProjectFile::Save(path, projectConfig, database, Names()))
	{
		error = "Couldn't write " + path.string();
		return false;
	}

	return true;
}

bool Session::LoadProject(const std::filesystem::path& path, std::string& error)
{
	engine.reset();
	hasDump = false;
	dumpGeneration++;

	auto loaded = ProjectFile::Load(path, database);

	if (!loaded)
	{
		error = loaded.error();
		return false;
	}

	config = std::move(loaded->config);
	loadedNames = std::move(loaded->names);
	configPath.clear();
	configSource = ConfigSource::Loaded;
	projectDirectory = path.parent_path();
	hasDump = true;

	return true;
}

void Session::PublishDump()
{
	Workspace::Populate(database);

	Workspace::SetProject({
	    .dumperVersion = "Version " UEDUMPER_VERSION,
	    .engineVersion = EngineVersionText(),
	    .projectName = State::projectName,
	    .baseAddress = State::process ? Workspace::Hex(State::process->MainModule().baseAddress, 12) : std::string(),
	    .workingDirectory = projectDirectory.string(),
	});
}

void Session::CloseProject()
{
	engine.reset();
	database.Clear();
	loadedNames.clear();
	hasDump = false;
	dumpGeneration++;

	config = EngineConfig();
	configPath.clear();
	configSource = ConfigSource::None;
	projectDirectory.clear();
}

void Session::Shutdown()
{
	CancelJob();

	if (worker.joinable())
		worker.join();

	engine.reset();
}
