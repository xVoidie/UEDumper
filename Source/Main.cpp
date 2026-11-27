#include "Common/Common.hpp"
#include "Common/Logger.hpp"

#include "UI/Windows/DumpProgress.hpp"
#include "UI/Windows/HelloWindow.hpp"
#include "UI/Windows/LiveEditor.hpp"
#include "UI/Windows/LogWindow.hpp"
#include "UI/Windows/MenuBar.hpp"
#include "UI/Windows/PackageViewerWindow.hpp"
#include "UI/Windows/PackageWindow.hpp"
#include "UI/Platform/Window.hpp"
#include "UI/Textures.hpp"

#include "Engine/Core/EngineCore.hpp"
#include "Engine/Unreal/UnrealLayout.hpp"
#include "Memory/Memory.hpp"
#include "Settings/EngineSettings.hpp"

int main()
{
	std::puts("Hello world! Do not close this window. Most of the log is in the imgui window, but some messages appear here.");

	Logger::log(LogLevel::Info, "MAIN", "**********************************");
	Logger::log(LogLevel::Info, "MAIN", "Loading UEDumper...");
	Logger::log(LogLevel::Info, "MAIN", "%s", EngineSettings::getDumperVersion().c_str());
	Logger::log(LogLevel::Info, "MAIN", "**********************************");

	if (!Window::create("UE Dumper", 1920, 1050))
	{
		Logger::log(LogLevel::Error, "MAIN", "Could not create the window!");
		return EXIT_FAILURE;
	}

	Logger::log(LogLevel::Debug, "MAIN", "Created window and renderer...");

	Memory();

	Textures::createDefaultTextures();

	EngineSettings::loadMacros();

	EngineCore::replaceOffsets(setOffsets());

	EngineSettings::loadUserSettings();

	UnrealLayout::build();

	bool done = false;

	while (!done)
	{
		Window::pollEvents(done);
		Window::beginFrame();

		const ImVec2 windowSize = Window::getSize();

		ImGui::SetNextWindowPos(ImVec2(0, 0));
		ImGui::SetNextWindowSize(windowSize);
		ImGui::Begin("MainWindow", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoTitleBar);

		windows::MenuBar::render();

		if (windows::DumpProgress::isAlreadyCompleted() && windows::LiveEditor::LiveEditorStarted())
		{
			windows::LiveEditor::renderLiveEditor();
		}
		else if (windows::HelloWindow::render())
		{
			if (!EngineSettings::liveEditorEnabled() || windows::DumpProgress::render())
			{
				windows::PackageWindow::render();
				windows::PackageViewerWindow::render();
			}
		}

		windows::LogWindow::render();

		windows::LogWindow::topmostCallback();
		windows::LiveEditor::topmostCallback();
		windows::PackageViewerWindow::topmostCallback();
		windows::PackageWindow::topmostCallback();

		ImGui::End();

		Window::endFrame();
	}

	Window::shutdown();

	return EXIT_SUCCESS;
}
