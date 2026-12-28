#pragma once

#include "Script/ScriptEngine.hpp"

#include <RmlUi/Core/DataModelHandle.h>

#include <expected>
#include <functional>
#include <memory>
#include <string>

namespace Rml
{
	class Event;
}

namespace ScriptWindow
{
	struct Handlers
	{
		std::function<std::unique_ptr<ScriptEngine>()> createEngine;
		std::function<bool()> canExport;
		std::function<std::expected<std::string, std::string>(const std::string& source, const std::string& name)> exportScript;
	};

	void SetHandlers(Handlers handlers);

	void Bind(Rml::DataModelConstructor& constructor);

	void Update();

	bool HandleKey(Rml::Event& event);

	[[nodiscard]] bool IsRunning();

	void Shutdown();
}
