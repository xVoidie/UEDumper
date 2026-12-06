#include "Apps/Desktop/Interface.hpp"

#include "Core/Base/Logger.hpp"
#include "Apps/Desktop/Platform/Window.hpp"
#include "Apps/Desktop/SampleData.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/Windows/DumpWindow.hpp"
#include "Apps/Desktop/Windows/EditorWindow.hpp"
#include "Apps/Desktop/Windows/HelloWindow.hpp"
#include "Apps/Desktop/Windows/LiveWindow.hpp"
#include "Apps/Desktop/Windows/LogWindow.hpp"
#include "Apps/Desktop/Windows/MenuBar.hpp"
#include "Apps/Desktop/Windows/Palette.hpp"
#include "Apps/Desktop/Windows/ProcessPicker.hpp"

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
					MenuBar::closeMenu(model);

				if (!event.GetTargetElement()->Closest(".context-menu"))
					EditorWindow::closePackageMenu();

				break;

			case Rml::EventId::Keydown: handleKey(event); break;

			case Rml::EventId::Drag:
				if (event.GetTargetElement()->GetId() == "dock-resize")
					LogWindow::resizeDock(model, event.GetParameter<float>("mouse_y", 0.0f));

				break;

			default: break;
			}
		}

	private:
		static void handleKey(Rml::Event& event)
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
				Palette::open();
				return;
			}

			if (altDown && (key == Rml::Input::KI_LEFT || key == Rml::Input::KI_RIGHT))
			{
				if (State::dialog.empty())
					EditorWindow::stepHistory(key == Rml::Input::KI_LEFT ? -1 : 1);

				return;
			}

			if (Palette::handleKey(key))
			{
				event.StopPropagation();
				return;
			}

			if (key != Rml::Input::KI_ESCAPE)
				return;

			if (EditorWindow::closePackageMenu())
				return;

			if (!State::dialog.empty())
			{
				if (State::dialog != "processing")
					State::closeDialog();

				return;
			}

			MenuBar::closeMenu(model);
		}
	};

	DocumentListener documentListener;

	bool loadFonts(const std::filesystem::path& fontDirectory)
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
				Logger::log(LogLevel::Warning, "INTERFACE", "Could not load font %s", entry.path().string().c_str());
		}

		return loadedCount > 0;
	}

	std::optional<std::string> readMarkup(const std::filesystem::path& path, const int depth)
	{
		constexpr std::string_view includeOpen = "<include src=\"";
		constexpr std::string_view includeClose = "\"/>";

		std::ifstream file(path, std::ios::binary);
		if (!file || depth > maximumIncludeDepth)
		{
			Logger::log(LogLevel::Error, "INTERFACE", "Could not read %s", path.string().c_str());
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

			const auto includedMarkup = readMarkup(path.parent_path() / markup.substr(sourceStart, sourceEnd - sourceStart), depth + 1);
			if (!includedMarkup)
				return std::nullopt;

			markup.replace(position, sourceEnd + includeClose.size() - position, *includedMarkup);
			position = markup.find(includeOpen, position + includedMarkup->size());
		}

		return markup;
	}

	void registerSharedTypes(Rml::DataModelConstructor& constructor)
	{
		if (auto tokenHandle = constructor.RegisterStruct<SampleData::TypeToken>())
		{
			tokenHandle.RegisterMember("text", &SampleData::TypeToken::text);
			tokenHandle.RegisterMember("style", &SampleData::TypeToken::style);
		}

		constructor.RegisterArray<std::vector<SampleData::TypeToken>>();
		constructor.RegisterArray<std::vector<Rml::String>>();
	}

	bool createDataModel()
	{
		Rml::DataModelConstructor constructor = context->CreateDataModel("app");
		if (!constructor)
			return false;

		registerSharedTypes(constructor);

		State::bind(constructor);
		MenuBar::bind(constructor);
		HelloWindow::bind(constructor);
		DumpWindow::bind(constructor);
		EditorWindow::bind(constructor);
		LiveWindow::bind(constructor);
		Palette::bind(constructor);
		ProcessPicker::bind(constructor);
		LogWindow::bind(constructor);

		model = constructor.GetModelHandle();
		State::setModel(model);
		return true;
	}

	void focusDialogInput()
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

bool Interface::initialize()
{
	Rml::SetSystemInterface(Window::getSystemInterface());
	Rml::SetRenderInterface(Window::getRenderInterface());

	if (!Rml::Initialise())
	{
		Logger::log(LogLevel::Error, "INTERFACE", "Could not initialise RmlUi");
		return false;
	}

	initialised = true;

	context = Rml::CreateContext("main", Window::getSize());
	if (!context)
	{
		Logger::log(LogLevel::Error, "INTERFACE", "Could not create the RmlUi context");
		return false;
	}

	context->SetDensityIndependentPixelRatio(Window::getDisplayScale());

	Rml::Debugger::Initialise(context);

	const auto resourceDirectory = Window::getResourceDirectory();

	if (!loadFonts(resourceDirectory / "Fonts"))
	{
		Logger::log(LogLevel::Error, "INTERFACE", "No fonts found in %s", (resourceDirectory / "Fonts").string().c_str());
		return false;
	}

	const auto sampleDataPath = resourceDirectory / "SampleData.json";

	if (!SampleData::load(sampleDataPath))
	{
		Logger::log(LogLevel::Error, "INTERFACE", "Could not load %s", sampleDataPath.string().c_str());
		return false;
	}

	if (!createDataModel())
	{
		Logger::log(LogLevel::Error, "INTERFACE", "Could not create the data model");
		return false;
	}

	const auto documentPath = resourceDirectory / "Documents" / "Main.rml";
	const auto markup = readMarkup(documentPath, 0);

	if (markup)
		document = context->LoadDocumentFromMemory(*markup, documentPath.generic_string());

	if (!document)
	{
		Logger::log(LogLevel::Error, "INTERFACE", "Could not load %s", documentPath.string().c_str());
		return false;
	}

	document->AddEventListener(Rml::EventId::Click, &documentListener);
	document->AddEventListener(Rml::EventId::Keydown, &documentListener, true);
	document->AddEventListener(Rml::EventId::Drag, &documentListener);

	document->Show();

	Logger::log(LogLevel::Info, "INTERFACE", "Loaded the interface with RmlUi %s", Rml::GetVersion().c_str());
	return true;
}

void Interface::update()
{
	State::update();

	HelloWindow::update(model);
	DumpWindow::update();
	EditorWindow::update(model);
	LiveWindow::update(model);
	Palette::update(model);
	ProcessPicker::update(model);
	LogWindow::update(model);

	context->Update();

	focusDialogInput();

	LogWindow::scrollToEnd(document);
}

void Interface::render()
{
	context->Render();
}

void Interface::shutdown()
{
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

Rml::Context* Interface::getContext()
{
	return context;
}
