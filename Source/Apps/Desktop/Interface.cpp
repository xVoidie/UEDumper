#include "Apps/Desktop/Interface.hpp"

#include "Core/Base/Logger.hpp"
#include "Apps/Desktop/Automation.hpp"
#include "Apps/Desktop/Platform/Window.hpp"
#include "Apps/Desktop/Session.hpp"
#include "Apps/Desktop/Workspace.hpp"
#include "Apps/Desktop/Settings.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/Windows/DumpWindow.hpp"
#include "Apps/Desktop/Windows/EngineConfigDialog.hpp"
#include "Apps/Desktop/Windows/EditorWindow.hpp"
#include "Apps/Desktop/Windows/HelloWindow.hpp"
#include "Apps/Desktop/Windows/LiveWindow.hpp"
#include "Apps/Desktop/Windows/LogWindow.hpp"
#include "Apps/Desktop/Windows/MenuBar.hpp"
#include "Apps/Desktop/Windows/Palette.hpp"
#include "Apps/Desktop/Windows/ProcessPicker.hpp"
#include "Apps/Desktop/Windows/ProjectPicker.hpp"

#include <RmlUi/Core.h>
#include <RmlUi/Debugger.h>

#include <fstream>
#include <optional>
#include <sstream>

namespace
{
	constexpr int maximumIncludeDepth = 8;

	bool initialised = false;

	Rml::Context* context = nullptr;
	Rml::ElementDocument* document = nullptr;
	Rml::DataModelHandle model;
	Rml::String focusedDialog;

	class DocumentListener final : public Rml::EventListener
	{
	public:
		void ProcessEvent(Rml::Event& event) override
		{
			switch (event.GetId())
			{
			case Rml::EventId::Click:
				if (!event.GetTargetElement()->Closest(".menu"))
					MenuBar::CloseMenu(model);

				if (!event.GetTargetElement()->Closest(".context-menu"))
					EditorWindow::ClosePackageMenu();

				break;

			case Rml::EventId::Keydown: HandleKey(event); break;

			case Rml::EventId::Drag:
				if (event.GetTargetElement()->GetId() == "dock-resize")
					LogWindow::ResizeDock(model, event.GetParameter<float>("mouse_y", 0.0f));

				break;

			default: break;
			}
		}

	private:
		static void HandleKey(Rml::Event& event)
		{
			const auto key = static_cast<Rml::Input::KeyIdentifier>(event.GetParameter<int>("key_identifier", 0));
			const bool controlDown = event.GetParameter<int>("ctrl_key", 0) != 0;
			const bool altDown = event.GetParameter<int>("alt_key", 0) != 0;

			if (key == Rml::Input::KI_F8)
			{
				Rml::Debugger::SetVisible(!Rml::Debugger::IsVisible());
				return;
			}

			if (controlDown && key == Rml::Input::KI_K)
			{
				Palette::Open();
				return;
			}

			if (altDown && (key == Rml::Input::KI_LEFT || key == Rml::Input::KI_RIGHT))
			{
				if (State::dialog.empty())
					EditorWindow::StepHistory(key == Rml::Input::KI_LEFT ? -1 : 1);

				return;
			}

			if (Palette::HandleKey(key))
			{
				event.StopPropagation();
				return;
			}

			if (key != Rml::Input::KI_ESCAPE)
				return;

			if (EditorWindow::ClosePackageMenu())
				return;

			if (!State::dialog.empty())
			{
				if (State::dialog != "processing")
					State::CloseDialog();

				return;
			}

			MenuBar::CloseMenu(model);
		}
	};

	DocumentListener documentListener;

	bool LoadFonts(const std::filesystem::path& fontDirectory)
	{
		std::error_code error;
		int loadedCount = 0;

		for (const auto& entry : std::filesystem::directory_iterator(fontDirectory, error))
		{
			if (entry.path().extension() != ".ttf")
				continue;

			const bool isFallback = entry.path().filename() == "Inter-Regular.ttf";

			if (Rml::LoadFontFace(entry.path().generic_string(), isFallback))
				loadedCount++;
			else
				Logger::Log(LogLevel::Warning, "INTERFACE", "Could not load font %s", entry.path().string().c_str());
		}

		return loadedCount > 0;
	}

	std::optional<std::string> ReadMarkup(const std::filesystem::path& path, const int depth)
	{
		constexpr std::string_view includeOpen = "<include src=\"";
		constexpr std::string_view includeClose = "\"/>";

		std::ifstream file(path, std::ios::binary);
		if (!file || depth > maximumIncludeDepth)
		{
			Logger::Log(LogLevel::Error, "INTERFACE", "Could not read %s", path.string().c_str());
			return std::nullopt;
		}

		std::stringstream buffer;
		buffer << file.rdbuf();

		auto markup = buffer.str();
		size_t position = markup.find(includeOpen);

		while (position != std::string::npos)
		{
			const size_t sourceStart = position + includeOpen.size();
			const size_t sourceEnd = markup.find(includeClose, sourceStart);

			if (sourceEnd == std::string::npos)
				break;

			const auto includedMarkup = ReadMarkup(path.parent_path() / markup.substr(sourceStart, sourceEnd - sourceStart), depth + 1);
			if (!includedMarkup)
				return std::nullopt;

			markup.replace(position, sourceEnd + includeClose.size() - position, *includedMarkup);
			position = markup.find(includeOpen, position + includedMarkup->size());
		}

		return markup;
	}

	void RegisterSharedTypes(Rml::DataModelConstructor& constructor)
	{
		if (auto tokenHandle = constructor.RegisterStruct<Workspace::TypeToken>())
		{
			tokenHandle.RegisterMember("text", &Workspace::TypeToken::text);
			tokenHandle.RegisterMember("style", &Workspace::TypeToken::style);
		}

		constructor.RegisterArray<std::vector<Workspace::TypeToken>>();
		constructor.RegisterArray<std::vector<Rml::String>>();
	}

	bool CreateDataModel()
	{
		Rml::DataModelConstructor constructor = context->CreateDataModel("app");
		if (!constructor)
			return false;

		RegisterSharedTypes(constructor);

		State::Bind(constructor);
		MenuBar::Bind(constructor);
		HelloWindow::Bind(constructor);
		DumpWindow::Bind(constructor);
		EngineConfigDialog::Bind(constructor);
		ProjectPicker::Bind(constructor);
		EditorWindow::Bind(constructor);
		LiveWindow::Bind(constructor);
		Palette::Bind(constructor);
		ProcessPicker::Bind(constructor);
		LogWindow::Bind(constructor);
		Automation::Bind(constructor);

		model = constructor.GetModelHandle();
		State::SetModel(model);
		return true;
	}

	void FocusDialogInput()
	{
		if (State::dialog == focusedDialog)
			return;

		focusedDialog = State::dialog;

		Rml::ElementList candidates;
		document->QuerySelectorAll(candidates, ".layer [autofocus]");

		for (auto* candidate : candidates)
		{
			if (!candidate->IsVisible(true))
				continue;

			candidate->Focus();
			return;
		}
	}
}

bool Interface::Initialize()
{
	Rml::SetSystemInterface(Window::GetSystemInterface());
	Rml::SetRenderInterface(Window::GetRenderInterface());

	if (!Rml::Initialise())
	{
		Logger::Log(LogLevel::Error, "INTERFACE", "Could not initialise RmlUi");
		return false;
	}

	initialised = true;

	context = Rml::CreateContext("main", Window::GetSize());
	if (!context)
	{
		Logger::Log(LogLevel::Error, "INTERFACE", "Could not create the RmlUi context");
		return false;
	}

	context->SetDensityIndependentPixelRatio(Window::GetDisplayScale());

	Rml::Debugger::Initialise(context);

	const auto resourceDirectory = Window::GetResourceDirectory();

	if (!LoadFonts(resourceDirectory / "Fonts"))
	{
		Logger::Log(LogLevel::Error, "INTERFACE", "No fonts found in %s", (resourceDirectory / "Fonts").string().c_str());
		return false;
	}

	if (!CreateDataModel())
	{
		Logger::Log(LogLevel::Error, "INTERFACE", "Could not create the data model");
		return false;
	}

	const auto documentPath = resourceDirectory / "Documents" / "Main.rml";
	const auto markup = ReadMarkup(documentPath, 0);

	if (markup)
		document = context->LoadDocumentFromMemory(*markup, documentPath.generic_string());

	if (!document)
	{
		Logger::Log(LogLevel::Error, "INTERFACE", "Could not load %s", documentPath.string().c_str());
		return false;
	}

	document->AddEventListener(Rml::EventId::Click, &documentListener);
	document->AddEventListener(Rml::EventId::Keydown, &documentListener, true);
	document->AddEventListener(Rml::EventId::Drag, &documentListener);

	document->Show();

	Logger::Log(LogLevel::Info, "INTERFACE", "Loaded the interface with RmlUi %s", Rml::GetVersion().c_str());
	return true;
}

void Interface::Update()
{
	Session::Update();

	State::Update();

	HelloWindow::Update(model);
	DumpWindow::Update();
	EditorWindow::Update(model);
	LiveWindow::Update(model);
	Palette::Update(model);
	ProcessPicker::Update(model);
	LogWindow::Update(model);
	Automation::Update(model);

	const bool settingsChanged = model.IsVariableDirty("light_theme") || model.IsVariableDirty("log_show_all") ||
	                             model.IsVariableDirty("mcp_enabled") || model.IsVariableDirty("mcp_port");

	if (settingsChanged)
		Settings::Save();

	context->Update();

	FocusDialogInput();
}

void Interface::Render()
{
	context->Render();
}

void Interface::Shutdown()
{
	Session::Shutdown();

	if (document)
	{
		document->RemoveEventListener(Rml::EventId::Click, &documentListener);
		document->RemoveEventListener(Rml::EventId::Keydown, &documentListener, true);
		document->RemoveEventListener(Rml::EventId::Drag, &documentListener);
	}

	if (initialised)
		Rml::Shutdown();

	initialised = false;

	context = nullptr;
	document = nullptr;
}

Rml::Context* Interface::GetContext()
{
	return context;
}

Rml::ElementDocument* Interface::GetDocument()
{
	return document;
}
