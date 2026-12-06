#include "Apps/Desktop/Windows/MenuBar.hpp"

#include "Core/Base/Logger.hpp"
#include "Apps/Desktop/SampleData.hpp"
#include "Apps/Desktop/Settings.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/Windows/EditorWindow.hpp"
#include "Apps/Desktop/Windows/LiveWindow.hpp"
#include "Apps/Desktop/Windows/LogWindow.hpp"
#include "Apps/Desktop/Windows/Palette.hpp"

#include <RmlUi/Core/Event.h>

namespace
{
	Rml::String openMenu;
	std::vector<Rml::String> undefinedTypes;

	void CopyUndefinedTypes()
	{
		std::string names;

		for (const auto& name : undefinedTypes)
		{
			if (!names.empty())
				names += '\n';

			names += name;
		}

		State::CopyText(names, "Copied " + std::to_string(undefinedTypes.size()) + " names");
	}

	void RunGenerator(const Rml::String& title, const std::string& firstStep, const Rml::String& toastMessage)
	{
		State::RunProcessing(title, { firstStep, "Done!" }, [toastMessage]
		                     { State::ShowToast(toastMessage); });
	}

	void CopyPackageNames()
	{
		std::string names;

		for (const auto& packageEntry : SampleData::Packages())
		{
			if (!names.empty())
				names += '\n';

			names += packageEntry.name;
		}

		State::CopyText(names, "Copied " + SampleData::FormatCount(SampleData::Packages().size()) + " package names");
		Logger::Log(LogLevel::Info, "PACKAGE", "Copied Package names to clipboard!");
	}

	void LoadProject()
	{
		const auto& project = SampleData::GetProject();
		const auto projectFile = project.workingDirectory + "\\" + project.projectName + ".uedproj";

		State::RunProcessing(
		    "Loading project", { "Loading project " + projectFile, "Project loaded!" },
		    []
		    {
			    State::projectName = SampleData::GetProject().projectName;
			    State::offline = true;

			    EditorWindow::Reset();
			    State::SetScreen("editor");
		    });
	}

	void StartLiveEditor()
	{
		State::CloseDialog();

		Logger::Log(LogLevel::Info, "LIVE", "Live editor started");

		LiveWindow::Refresh();
		State::SetScreen("live");
	}

	void RunMenuAction(const Rml::String& action)
	{
		const auto workingDirectory = State::ProjectFolder();

		if (action == "load_project")
			LoadProject();
		else if (action == "save_project")
			State::RunProcessing("Saving project", { "Saving to disk...", "Saved!" });
		else if (action == "generate_sdk")
			RunGenerator("Generating SDK", "Creating SDK...", "SDK written to " + workingDirectory + "\\SDK");
		else if (action == "generate_internal_sdk")
			RunGenerator("Generating internal SDK", "Creating SDK...", "Internal SDK written to " + workingDirectory + "\\SDK");
		else if (action == "generate_mdk")
			RunGenerator("Generating MDK", "Creating MDK...", "MDK written to " + workingDirectory + "\\MDK");
		else if (action == "generate_dumpspace")
			RunGenerator("Generating Dumpspace files", "Creating Dumpspace files...", "Dumpspace files written to " + workingDirectory + "\\Dumpspace");
		else if (action == "generate_fnames")
			RunGenerator("Generating FName dump", "Creating FNames file...", "FNames.txt written");
		else if (action == "export_log")
			LogWindow::ExportLog();
		else if (action == "undefined_structs")
		{
			Logger::Log(LogLevel::Info, "PACKAGEWINDOW", "Getting undefined structs...");
			Logger::Log(LogLevel::Info, "PACKAGEWINDOW", "Done!");
			undefinedTypes = SampleData::UndefinedTypes();

			State::Dirty("undefined_types");
			State::OpenDialog("undefined");
		}
		else if (action == "copy_undefined")
			CopyUndefinedTypes();
		else if (action == "copy_package_names")
			CopyPackageNames();
		else if (action == "save_changes")
		{
			Logger::Log(LogLevel::Info, "ENGINECORE", "Saved StructDefinitions.h to %s", workingDirectory.c_str());
			State::ShowToast("Wrote StructDefinitions.h");
		}
		else if (action == "toggle_guess_class")
			LiveWindow::ToggleGuessClass();
		else if (action == "clear_superclass_cache")
			Logger::Log(LogLevel::Info, "LIVE", "Cleared superclass cache!");
		else if (action == "request_live")
			State::OpenDialog("live-launch");
		else if (action == "request_exit_live")
			State::OpenDialog("live-quit");
		else if (action == "confirm_live")
			StartLiveEditor();
		else if (action == "confirm_exit_live")
		{
			State::CloseDialog();
			State::SetScreen("editor");
		}
		else if (action == "follow")
			State::ShowToast("Opens twitter.com/Spuckwaffel");
		else if (action == "open_settings")
			State::OpenDialog("settings");
		else if (action == "open_palette")
			Palette::Open();
	}

	void MenuAction(Rml::DataModelHandle model, Rml::Event&, const Rml::VariantList& arguments)
	{
		if (arguments.empty())
			return;

		const auto action = arguments[0].Get<Rml::String>();

		if (action != "toggle_guess_class")
			MenuBar::CloseMenu(model);

		RunMenuAction(action);
	}
}

void MenuBar::Bind(Rml::DataModelConstructor& constructor)
{
	constructor.Bind("open_menu", &openMenu);
	constructor.Bind("light_theme", &Settings::lightTheme);

	constructor.Bind("undefined_types", &undefinedTypes);

	constructor.BindEventCallback("menu_action", &MenuAction);
}

void MenuBar::CloseMenu(Rml::DataModelHandle model)
{
	if (openMenu.empty())
		return;

	openMenu.clear();
	model.DirtyVariable("open_menu");
}
