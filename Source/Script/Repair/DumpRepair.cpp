#include "Script/Repair/DumpRepair.hpp"

#include "Core/Base/Logger.hpp"
#include "Script/DecryptionScript.hpp"

#include <chrono>
#include <format>
#include <fstream>
#include <iterator>
#include <utility>

namespace
{
	constexpr const char* logOrigin = "REPAIR";

	std::filesystem::path GeneratedScriptPath(const Process& process)
	{
		return std::filesystem::path("Decryption") / (std::filesystem::path(process.Name()).stem().string() + ".Repair.lua");
	}

	std::string ReadText(const std::filesystem::path& path)
	{
		std::ifstream file(path, std::ios::binary);

		return std::string(std::istreambuf_iterator<char>(file), {});
	}

	bool WriteText(const std::filesystem::path& path, const std::string& text)
	{
		std::error_code errorCode;
		std::filesystem::create_directories(path.parent_path(), errorCode);

		std::ofstream file(path, std::ios::binary);
		file.write(text.data(), static_cast<std::streamsize>(text.size()));
		file.close();

		return static_cast<bool>(file);
	}

	std::string ScriptWarningsSince(const int firstEntry)
	{
		std::string text;

		for (const auto& entry : Logger::GetEntries(firstEntry, Logger::GetEntryCount() - firstEntry))
		{
			if (entry.origin == "DECRYPTION" && entry.level != LogLevel::Info)
				text += entry.message + "\n";
		}

		return text.empty() ? text : "\nProblems in the script:\n" + text;
	}

	void ApplyOffsets(EngineConfig& config, const DumpRepair::Fix& fix)
	{
		for (const auto& [memberPath, offset] : fix.memberOffsets)
		{
			if (offset)
				config.memberOffsetOverrides[memberPath] = *offset;
			else
				config.memberOffsetOverrides.erase(memberPath);
		}

		for (const auto& [name, rva] : fix.globals)
			config.SetOffsetRva(name, rva.value_or(0));
	}
}

namespace DumpRepair
{
	Result SetUp(const Process& process, EngineSetup& setup, const std::filesystem::path& configDirectory, const bool ignoreChecks, const DumpProgress* progress)
	{
		setup.step = "Loading the decryption script";

		auto decryption = DecryptionScript::Load(setup.config, configDirectory, [&process]() { return &process; });

		if (!decryption)
			return { nullptr, Problem{ setup.step, decryption.error() } };

		auto engine = Engine::Create(process, setup.config, std::move(*decryption), std::nullopt, &setup);

		if (!engine)
			return { nullptr, Problem{ setup.step, engine.error() } };

		setup.config = (*engine)->Config();
		setup.step = "Checking the setup";

		auto checks = EngineChecks::Run(**engine, progress);
		const auto* failure = EngineChecks::FirstFailure(checks);

		for (const auto& check : checks)
		{
			if (check.state == EngineCheck::State::Warning)
				Logger::Log(LogLevel::Warning, logOrigin, "%s: %s", check.name.c_str(), check.summary.c_str());
		}

		if (!failure)
			return { std::move(*engine), std::nullopt };

		if (ignoreChecks)
		{
			Logger::Log(LogLevel::Warning, logOrigin, "Continuing although a check failed: %s: %s", failure->name.c_str(), failure->summary.c_str());
			return { std::move(*engine), std::nullopt };
		}

		setup.config.detectionDone = false;

		const auto message = std::format("{}: {}.", failure->name, failure->summary);

		return { std::move(*engine), Problem{ setup.step, message, std::move(checks), true } };
	}

	std::string Test(const Process& process, const EngineSetup& setup, const std::filesystem::path& configDirectory, const Fix& fix)
	{
		auto candidate = setup;
		candidate.config.detectionDone = false;
		ApplyOffsets(candidate.config, fix);

		std::filesystem::path temporaryScript;

		if (fix.script)
		{
			const auto uniqueNumber = std::chrono::steady_clock::now().time_since_epoch().count();
			temporaryScript = std::filesystem::temp_directory_path() / std::format("UEDumper-Repair-{}.lua", uniqueNumber);

			if (!WriteText(temporaryScript, *fix.script))
				return "FAILED: couldn't write " + temporaryScript.string() + "\n";

			candidate.config.decryptionScript = temporaryScript.string();
		}

		const int firstLogEntry = Logger::GetEntryCount();
		const auto result = SetUp(process, candidate, configDirectory);
		const auto warnings = ScriptWarningsSince(firstLogEntry);

		if (!temporaryScript.empty())
		{
			std::error_code errorCode;
			std::filesystem::remove(temporaryScript, errorCode);
		}

		if (!result.problem)
			return "PASSED: every required check passes with this fix. Use apply_fix with the same arguments to save it and continue the dump.\n\n" + EngineChecks::Describe(EngineChecks::Run(*result.engine)) + warnings;

		return "FAILED: this fix isn't enough yet. Nothing was changed.\n\n" + Describe(*result.problem) + warnings;
	}

	std::expected<std::string, std::string> Apply(const Process& process, EngineSetup& setup, const std::filesystem::path& configDirectory, const Fix& fix)
	{
		std::string summary;

		if (fix.script)
		{
			const auto relativePath = GeneratedScriptPath(process);
			const auto path = configDirectory / relativePath;

			if (!WriteText(path, *fix.script))
				return std::unexpected("Couldn't write " + path.string());

			setup.config.decryptionScript = relativePath.generic_string();
			summary += "Saved the decryption script to " + path.string() + "\n";
		}

		ApplyOffsets(setup.config, fix);
		setup.config.detectionDone = false;

		if (!fix.memberOffsets.empty() || !fix.globals.empty())
			summary += std::format("Changed {} member offsets and {} addresses\n", fix.memberOffsets.size(), fix.globals.size());

		return summary;
	}

	std::string Describe(const Problem& problem)
	{
		return std::format("Step: {}\nProblem: {}\n{}", problem.step, problem.message, problem.checks.empty() ? std::string() : "\nChecks:\n" + EngineChecks::Describe(problem.checks));
	}

	std::string Report(const Process& process, const Problem& problem, const EngineSetup& setup, const std::filesystem::path& configDirectory)
	{
		const auto& config = setup.config;
		const auto& module = process.MainModule();

		auto text = "The dump is paused. The game stays attached, and everything found so far is kept.\n\n" + Describe(problem);

		text += std::format("\nGame: {} (PID {}), {} at 0x{:X}, size 0x{:X}, engine {}\n", process.Name(), process.Id(), module.name, module.baseAddress, module.size, config.VersionName());

		for (const auto* name : { "GNames", "GObjects", "GWorld", "GEngine", "ProcessEvent" })
		{
			const auto rva = Engine::ResolveRva(config, &process, name);
			text += rva ? std::format("{}: +0x{:X}\n", name, rva) : std::format("{}: not found\n", name);
		}

		if (config.decryptionScript.empty())
		{
			text += "Decryption script: none\n";
		}
		else
		{
			const auto path = DecryptionScript::ResolvePath(config.decryptionScript, configDirectory);
			text += std::format("Decryption script: {}\n\n{}\n", path.string(), ReadText(path));
		}

		return text;
	}
}
