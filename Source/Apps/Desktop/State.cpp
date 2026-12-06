#include "Apps/Desktop/State.hpp"

#include "Core/Base/Logger.hpp"
#include "Apps/Desktop/SampleData.hpp"

#include <RmlUi/Core/Core.h>
#include <RmlUi/Core/SystemInterface.h>

#include <chrono>
#include <format>

namespace
{
	using Clock = std::chrono::steady_clock;

	constexpr auto toastDuration = std::chrono::milliseconds(1600);
	constexpr auto processingDuration = std::chrono::milliseconds(1000);

	Rml::DataModelHandle modelHandle;

	Rml::String dumperVersion = "Version " UEDUMPER_VERSION;
	Rml::String rmluiVersion;

	Rml::String toastText;
	bool toastVisible = false;
	Clock::time_point toastHideTime;

	Rml::String processingTitle;
	Rml::String processingWidth = "0%";
	Clock::time_point processingStartTime;
	std::vector<std::string> processingSteps;
	std::function<void()> processingDone;

	Rml::String EngineShortName()
	{
		auto engineVersion = SampleData::GetProject().engineVersion;

		constexpr std::string_view enginePrefix = "Unreal Engine";

		if (engineVersion.starts_with(enginePrefix))
			engineVersion.replace(0, enginePrefix.size(), "UE");

		return engineVersion;
	}

	void UpdateToast()
	{
		if (!toastVisible || Clock::now() < toastHideTime)
			return;

		toastVisible = false;
		modelHandle.DirtyVariable("toast_visible");
	}

	void UpdateProcessing()
	{
		if (State::dialog != "processing")
			return;

		const auto elapsed = Clock::now() - processingStartTime;
		const double progress = std::min(1.0, std::chrono::duration<double>(elapsed) / processingDuration);

		processingWidth = std::format("{}%", static_cast<int>(progress * 100.0));
		modelHandle.DirtyVariable("processing_width");

		if (progress < 1.0)
			return;

		for (size_t index = 1; index < processingSteps.size(); index++)
			Logger::Log(LogLevel::Info, "PACKAGEWINDOW", "%s", processingSteps[index].c_str());

		State::CloseDialog();

		auto onDone = std::move(processingDone);
		processingDone = {};

		if (onDone)
			onDone();
	}
}

void State::Bind(Rml::DataModelConstructor& constructor)
{
	rmluiVersion = Rml::GetVersion();

	constructor.Bind("screen", &screen);
	constructor.Bind("configured", &configured);
	constructor.Bind("offline", &offline);
	constructor.Bind("dialog", &dialog);
	constructor.Bind("project_name", &projectName);
	constructor.Bind("project_created", &projectCreated);
	constructor.BindFunc("process_found", [](Rml::Variant& value)
	                     { value = process.has_value(); });

	constructor.Bind("dumper_version", &dumperVersion);
	constructor.Bind("rmlui_version", &rmluiVersion);

	constructor.Bind("toast_text", &toastText);
	constructor.Bind("toast_visible", &toastVisible);
	constructor.Bind("processing_title", &processingTitle);
	constructor.Bind("processing_width", &processingWidth);

	constructor.BindFunc("has_packages", [](Rml::Variant& value)
	                     { value = HasPackages(); });
	constructor.BindFunc("engine_version", [](Rml::Variant& value)
	                     { value = SampleData::GetProject().engineVersion; });
	constructor.BindFunc("engine_short", [](Rml::Variant& value)
	                     { value = EngineShortName(); });
	constructor.BindFunc("process_name", [](Rml::Variant& value)
	                     { value = process ? process->Name() : Rml::String(); });
	constructor.BindFunc(
	    "base_address", [](Rml::Variant& value)
	    { value = process ? SampleData::Hex(process->MainModule().baseAddress, 12) : Rml::String(); });

	constructor.BindFunc(
	    "process_id_text", [](Rml::Variant& value)
	    { value = process ? SampleData::Hex(process->Id(), 5) : Rml::String(); });

	constructor.BindFunc(
	    "status_text",
	    [](Rml::Variant& value)
	    {
		    if (screen == "dumping")
			    value = Rml::String("Dumping");
		    else if (screen == "live")
			    value = Rml::String("Live");
		    else if (offline)
			    value = Rml::String("Offline");
		    else if (process || HasPackages())
			    value = Rml::String("Attached");
		    else
			    value = Rml::String("No process");
	    });

	constructor.BindFunc(
	    "status_state",
	    [](Rml::Variant& value)
	    {
		    if (screen == "dumping")
			    value = Rml::String("busy");
		    else if (screen == "live")
			    value = Rml::String("live");
		    else if (!offline && (process || HasPackages()))
			    value = Rml::String("attached");
		    else
			    value = Rml::String("idle");
	    });

	constructor.BindFunc("project_folder", [](Rml::Variant& value)
	                     { value = ProjectFolder(); });

	constructor.BindEventCallback(
	    "copy_text",
	    [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList& arguments)
	    {
		    if (arguments.size() < 2)
			    return;

		    CopyText(arguments[0].Get<Rml::String>(), arguments[1].Get<Rml::String>());
	    });

	constructor.BindEventCallback(
	    "close_dialog",
	    [](Rml::DataModelHandle, Rml::Event&, const Rml::VariantList&)
	    {
		    if (dialog != "processing")
			    CloseDialog();
	    });
}

void State::SetModel(const Rml::DataModelHandle model)
{
	modelHandle = model;
}

Rml::DataModelHandle State::Model()
{
	return modelHandle;
}

void State::Update()
{
	UpdateToast();

	UpdateProcessing();
}

void State::Dirty(const Rml::String& variableName)
{
	modelHandle.DirtyVariable(variableName);
}

void State::SetScreen(const Rml::String& screenName)
{
	screen = screenName;

	modelHandle.DirtyAllVariables();
}

void State::OpenDialog(const Rml::String& dialogName)
{
	dialog = dialogName;

	modelHandle.DirtyVariable("dialog");
}

void State::CloseDialog()
{
	dialog.clear();

	modelHandle.DirtyVariable("dialog");
}

bool State::HasPackages()
{
	return screen == "editor" || screen == "live";
}

std::string State::ProjectFolder()
{
	auto folder = SampleData::GetProject().workingDirectory;
	const auto& sampleName = SampleData::GetProject().projectName;

	if (const auto position = folder.rfind(sampleName); position != std::string::npos && !projectName.empty())
		folder.replace(position, sampleName.size(), projectName);

	return folder;
}

void State::ShowToast(const Rml::String& message)
{
	toastText = message;
	toastVisible = true;
	toastHideTime = Clock::now() + toastDuration;

	modelHandle.DirtyVariable("toast_text");
	modelHandle.DirtyVariable("toast_visible");
}

void State::CopyText(const Rml::String& text, const Rml::String& toastMessage)
{
	Rml::GetSystemInterface()->SetClipboardText(text);

	ShowToast(toastMessage);
}

void State::RunProcessing(
    const Rml::String& title, const std::vector<std::string>& steps, std::function<void()> onDone)
{
	processingTitle = title;
	processingWidth = "0%";
	processingStartTime = Clock::now();
	processingSteps = steps;
	processingDone = std::move(onDone);

	if (!steps.empty())
		Logger::Log(LogLevel::Info, "PACKAGEWINDOW", "%s", steps.front().c_str());

	modelHandle.DirtyVariable("processing_title");
	modelHandle.DirtyVariable("processing_width");

	OpenDialog("processing");
}
