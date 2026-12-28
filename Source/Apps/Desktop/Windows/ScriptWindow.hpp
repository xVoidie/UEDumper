#pragma once

#include "Script/ScriptEngine.hpp"

#include <RmlUi/Core/DataModelHandle.h>

#include <expected>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>

namespace Rml
{
	class Event;
}

namespace ScriptWindow
{
	struct Task
	{
		std::function<ScriptResult()> run;
		std::function<void()> stop;
		std::function<std::string()> activity;
	};

	struct Handlers
	{
		std::function<std::unique_ptr<ScriptEngine>()> createEngine;
		std::function<bool()> hasDump;
		std::function<std::expected<std::string, std::string>(const std::string& source, const std::string& name)> exportScript;
		std::filesystem::path decryptionFolder;
		std::function<std::filesystem::path()> usedDecryption;
		std::function<bool(const std::filesystem::path& path)> useDecryption;
		std::function<Task(const std::filesystem::path& path)> testDecryption;
	};

	void SetHandlers(Handlers handlers);

	void Bind(Rml::DataModelConstructor& constructor);

	void Update();

	void OpenDecryption(const std::filesystem::path& path);

	bool HandleKey(Rml::Event& event);

	[[nodiscard]] bool IsRunning();

	void Shutdown();
}
