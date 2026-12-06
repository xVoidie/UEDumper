#include "Apps/Desktop/Windows/HelloWindow.hpp"

#include "Core/Base/Logger.hpp"
#include "Apps/Desktop/SampleData.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/Windows/DumpWindow.hpp"

#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/StringUtilities.h>

#include <algorithm>
#include <cctype>
#include <charconv>

namespace
{
	constexpr size_t minimumProjectNameLength = 5;

	Rml::String projectInput;
	Rml::String projectError;
	Rml::String processMode = "name";
	bool processIdInHex = true;
	Rml::String processValue;
	Rml::String processError;

	bool canCreateProject()
	{
		return Rml::StringUtilities::StripWhitespace(projectInput).size() >= minimumProjectNameLength;
	}

	bool isDigitString(const Rml::String& text, const bool allowHex)
	{
		return std::ranges::all_of(
		    text, [allowHex](const char character)
		    { return allowHex ? std::isxdigit(static_cast<unsigned char>(character)) : std::isdigit(static_cast<unsigned char>(character)); });
	}

	void createProject(Rml::DataModelHandle model, Rml::Event&, const Rml::VariantList&)
	{
		if (!canCreateProject())
			return;

		const auto name = Rml::StringUtilities::StripWhitespace(projectInput);

		if (name.find_first_of("<>:\"/\\|?*") != Rml::String::npos)
		{
			projectError = "Couldn't create the folder. The project may already exist, or the name isn't a valid folder name.";
			model.DirtyVariable("project_error");
			return;
		}

		projectError.clear();

		State::projectName = name;
		State::projectCreated = true;

		model.DirtyAllVariables();

		Logger::log(LogLevel::Info, "ENGINESETTINGS", "Created project folder %s", State::projectFolder().c_str());
	}

	void findProcess(Rml::DataModelHandle model, Rml::Event&, const Rml::VariantList&)
	{
		const auto value = Rml::StringUtilities::StripWhitespace(processValue);
		const bool useProcessId = processMode == "pid";

		model.DirtyVariable("process_error");

		if (value.empty())
		{
			processError = useProcessId ? "Enter a process ID." : "Enter the name of the game executable.";
			return;
		}

		if (useProcessId && !isDigitString(value, processIdInHex))
		{
			processError = processIdInHex ? "Use hexadecimal digits only." : "Use decimal digits only.";
			return;
		}

		uint32_t processId = 0;

		if (useProcessId)
		{
			const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), processId, processIdInHex ? 16 : 10);

			if (error != std::errc())
			{
				processError = "That process ID is too large.";
				return;
			}
		}
		else
		{
			processId = Process::find(value);

			if (!processId)
			{
				processError = "No running process is called " + value + ".";
				return;
			}
		}

		HelloWindow::attachProcess(processId);
	}

	void startDump(Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&)
	{
		if (!State::projectCreated || !State::process)
			return;

		Logger::log(LogLevel::Info, "MAIN", "Target application: %s", State::process->name().c_str());

		DumpWindow::start();
	}
}

void HelloWindow::bind(Rml::DataModelConstructor& constructor)
{
	constructor.Bind("project_input", &projectInput);
	constructor.Bind("project_error", &projectError);
	constructor.Bind("process_mode", &processMode);
	constructor.Bind("process_hex", &processIdInHex);
	constructor.Bind("process_value", &processValue);
	constructor.Bind("process_error", &processError);

	constructor.BindFunc("can_create", [](Rml::Variant& value)
	                     { value = canCreateProject(); });
	constructor.BindFunc("can_dump", [](Rml::Variant& value)
	                     { value = State::projectCreated && State::process.has_value(); });

	constructor.BindFunc(
	    "process_placeholder",
	    [](Rml::Variant& value)
	    {
		    if (processMode == "name")
			    value = Rml::String("UEGame-Win64-Shipping.exe");
		    else
			    value = Rml::String(processIdInHex ? "4A2C" : "18988");
	    });

	constructor.BindEventCallback("create_project", &createProject);
	constructor.BindEventCallback("find_process", &findProcess);
	constructor.BindEventCallback("start_dump", &startDump);
}

void HelloWindow::update(Rml::DataModelHandle model)
{
	if (model.IsVariableDirty("project_input"))
		model.DirtyVariable("can_create");

	if (model.IsVariableDirty("process_mode") || model.IsVariableDirty("process_hex"))
		model.DirtyVariable("process_placeholder");
}

void HelloWindow::attachProcess(const uint32_t processId)
{
	auto attached = Process::attach(processId);

	if (!attached)
	{
		processError = Process::describe(attached.error());
		State::model().DirtyVariable("process_error");

		Logger::log(LogLevel::Error, "MEMORY", "Couldn't attach to PID %u: %s", processId, processError.c_str());
		return;
	}

	processError.clear();
	State::process = std::move(*attached);

	State::model().DirtyAllVariables();

	const auto& mainModule = State::process->mainModule();

	Logger::log(
	    LogLevel::Info, "MEMORY", "Attached to %s (PID %s)", State::process->name().c_str(),
	    SampleData::hex(processId, 5).c_str());

	Logger::log(
	    LogLevel::Info, "MEMORY", "Main module %s at %s, size %s", mainModule.name.c_str(),
	    SampleData::hex(mainModule.baseAddress, 12).c_str(), SampleData::hex(mainModule.size).c_str());
}
