#include "Apps/Desktop/Windows/MenuBar.hpp"

#include "Core/Base/Logger.hpp"
#include "Apps/Desktop/SampleData.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/Windows/EditorWindow.hpp"
#include "Apps/Desktop/Windows/LiveWindow.hpp"
#include "Apps/Desktop/Windows/LogWindow.hpp"
#include "Apps/Desktop/Windows/Palette.hpp"

#include <RmlUi/Core/Event.h>

namespace
{
	Rml::String openMenu;
	bool lightTheme = false;
	std::vector<Rml::String> undefinedTypes;

	void copyUndefinedTypes()
	{
		std::string names;

		for (const auto& name : undefinedTypes)
		{
			if (!names.empty())
				names += '\n';

			names += name;
		}

		State::copyText(names, "Copied " + std::to_string(undefinedTypes.size()) + " names");
	}

	void runGenerator(const Rml::String& title, const std::string& firstStep, const Rml::String& toastMessage)
	{
		State::runProcessing(title, { firstStep, "Done!" }, [toastMessage]
		                     { State::showToast(toastMessage); });
	}

	void copyPackageNames()
	{
		std::string names;

		for (const auto& packageEntry : SampleData::packages())
		{
			if (!names.empty())
				names += '\n';

			names += packageEntry.name;
		}

		State::copyText(names, "Copied " + SampleData::formatCount(SampleData::packages().size()) + " package names");
		Logger::log(LogLevel::Info, "PACKAGE", "Copied Package names to clipboard!");
	}

	void loadProject()
	{
		const auto& project = SampleData::project();
		const auto projectFile = project.workingDirectory + "\\" + project.projectName + ".uedproj";

		State::runProcessing(
		    "Loading project", { "Loading project " + projectFile, "Project loaded!" },
		    []
		    {
			    State::projectName = SampleData::project().projectName;
			    State::offline = true;

			    EditorWindow::reset();
			    State::setScreen("editor");
		    });
	}

	void startLiveEditor()
	{
		State::closeDialog();

		Logger::log(LogLevel::Info, "LIVE", "Live editor started");

		LiveWindow::refresh();
		State::setScreen("live");
	}

	void runMenuAction(const Rml::String& action)
	{
		const auto workingDirectory = State::projectFolder();

		if (action == "load_project")
			loadProject();
		else if (action == "save_project")
			State::runProcessing("Saving project", { "Saving to disk...", "Saved!" });
		else if (action == "generate_sdk")
			runGenerator("Generating SDK", "Creating SDK...", "SDK written to " + workingDirectory + "\\SDK");
		else if (action == "generate_internal_sdk")
			runGenerator("Generating internal SDK", "Creating SDK...", "Internal SDK written to " + workingDirectory + "\\SDK");
		else if (action == "generate_mdk")
			runGenerator("Generating MDK", "Creating MDK...", "MDK written to " + workingDirectory + "\\MDK");
		else if (action == "generate_dumpspace")
			runGenerator("Generating Dumpspace files", "Creating Dumpspace files...", "Dumpspace files written to " + workingDirectory + "\\Dumpspace");
		else if (action == "generate_fnames")
			runGenerator("Generating FName dump", "Creating FNames file...", "FNames.txt written");
		else if (action == "export_log")
			LogWindow::exportLog();
		else if (action == "undefined_structs")
		{
			Logger::log(LogLevel::Info, "PACKAGEWINDOW", "Getting undefined structs...");
			Logger::log(LogLevel::Info, "PACKAGEWINDOW", "Done!");
			undefinedTypes = SampleData::undefinedTypes();

			State::dirty("undefined_types");
			State::openDialog("undefined");
		}
		else if (action == "copy_undefined")
			copyUndefinedTypes();
		else if (action == "copy_package_names")
			copyPackageNames();
		else if (action == "save_changes")
		{
			Logger::log(LogLevel::Info, "ENGINECORE", "Saved StructDefinitions.h to %s", workingDirectory.c_str());
			State::showToast("Wrote StructDefinitions.h");
		}
		else if (action == "toggle_guess_class")
			LiveWindow::toggleGuessClass();
		else if (action == "clear_superclass_cache")
			Logger::log(LogLevel::Info, "LIVE", "Cleared superclass cache!");
		else if (action == "request_live")
			State::openDialog("live-launch");
		else if (action == "request_exit_live")
			State::openDialog("live-quit");
		else if (action == "confirm_live")
			startLiveEditor();
		else if (action == "confirm_exit_live")
		{
			State::closeDialog();
			State::setScreen("editor");
		}
		else if (action == "follow")
			State::showToast("Opens twitter.com/Spuckwaffel");
		else if (action == "open_settings")
			State::openDialog("settings");
		else if (action == "open_palette")
			Palette::open();
	}

	void menuAction(Rml::DataModelHandle model, Rml::Event&, const Rml::VariantList& arguments)
	{
		if (arguments.empty())
			return;

		const auto action = arguments[0].Get<Rml::String>();

		if (action != "toggle_guess_class")
			MenuBar::closeMenu(model);

		runMenuAction(action);
	}
}

void MenuBar::bind(Rml::DataModelConstructor& constructor)
{
	constructor.Bind("open_menu", &openMenu);
	constructor.Bind("light_theme", &lightTheme);

	constructor.Bind("undefined_types", &undefinedTypes);

	constructor.BindEventCallback("menu_action", &menuAction);
}

void MenuBar::closeMenu(Rml::DataModelHandle model)
{
	if (openMenu.empty())
		return;

	openMenu.clear();
	model.DirtyVariable("open_menu");
}
