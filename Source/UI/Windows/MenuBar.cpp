#include "UI/Windows/MenuBar.hpp"

#include "UI/Windows/LiveEditor.hpp"
#include "UI/Windows/DumpProgress.hpp"
#include "UI/Windows/HelloWindow.hpp"
#include "Common/Logger.hpp"
#include "UI/Windows/LogWindow.hpp"
#include "UI/Windows/PackageWindow.hpp"
#include "UI/Theme.hpp"
#include "UI/Widgets.hpp"
#include "UI/Platform/Window.hpp"
#include "UI/Assets/IconsFontAwesome.hpp"
#include "UI/Textures.hpp"
#include "Settings/EngineSettings.hpp"

void windows::MenuBar::renderHelpWindow()
{
	const ImVec2 bigWindow = Window::getSize();
	ImGui::PushStyleVar(ImGuiStyleVar_WindowTitleAlign, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowFocus();
	ImGui::Begin("Help", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove);
	ImGui::SetWindowSize(ImVec2(800, 590), ImGuiCond_Once);
	const ImVec2 smallWindow = ImGui::GetWindowSize();
	ImGui::SetWindowPos(ImVec2(bigWindow.x / 2 - smallWindow.x / 2, bigWindow.y / 2 - smallWindow.y / 2));
	ImGui::PopStyleVar();
	ImGui::Image(Textures::get("logo"), ImVec2(230, 230));
	ImGui::SameLine();
	ImGui::BeginChild("HelpChild", ImVec2(520, 280), false, ImGuiWindowFlags_NoScrollWithMouse);
	ImGui::TextWrapped("UE Dumper by Spuckwaffel. All rights reserved. Designed for personal use.");
	if (ImGui::Button(merge(ICON_FA_LINK, " Follow")))
		Window::openUrl("https://twitter.com/Spuckwaffel");
	ImGui::EndChild();
	ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 50);
	constexpr auto childSize = ImVec2(783, 310);
	drawEngineSettings(childSize, &bRenderHelpWindow);
	ImGui::End();
}

windows::MenuBar::MenuBar()
{
}

void windows::MenuBar::render()
{
	const bool dumping = DumpProgress::isBusy();

	Widgets::sameLineEx(0, -5);
	if (ImGui::Button("Project"))
	{
		ImGui::OpenPopup("ProjectPopup");
	}
	Widgets::sameLineEx(5, -5);
	if (ImGui::Button("Edit"))
	{
		ImGui::OpenPopup("EditPopup");
	}
	Widgets::sameLineEx(5, -5);

	if ((!EngineSettings::liveEditorEnabled() && HelloWindow::isCompleted()) || DumpProgress::isAlreadyCompleted())
	{
		ImGui::BeginDisabled(!EngineSettings::liveEditorEnabled() || dumping);
		static bool bLiveTriggered = false;
		if (!LiveEditor::LiveEditorStarted())
		{
			if (ImGui::Button("Live editor"))
				bLiveTriggered = true;
			if (bLiveTriggered && LiveEditor::renderLaunchPopup())
				bLiveTriggered = false;
		}
		else
		{
			if (ImGui::Button("SDK editor"))
				bLiveTriggered = true;
			if (bLiveTriggered && LiveEditor::renderQuitPopup())
				bLiveTriggered = false;
		}
		ImGui::EndDisabled();
	}
	Widgets::sameLineEx(5, -5);
	if (ImGui::Button("Help") && !dumping)
	{
		bRenderHelpWindow = true;
	}

	if (ImGui::BeginPopup("EditPopup"))
	{
		LogWindow::renderEditPopup();
		if (!dumping)
		{
			PackageWindow::renderEditPopup();
			LiveEditor::renderEditPopUp();
		}

		ImGui::EndPopup();
	}
	if (ImGui::BeginPopup("ProjectPopup"))
	{
		if (!dumping)
		{
			PackageWindow::renderProjectPopup();
			HelloWindow::renderProjectPopup();
		}

		ImGui::EndPopup();
	}

	if (!EngineSettings::liveEditorEnabled() && HelloWindow::isCompleted())
	{
		Widgets::sameLineEx(20, -5);
		ImGui::TextColored(Theme::Colors::grayedOut, "OFFLINE MODE");
	}

	if (bRenderHelpWindow)
	{
		renderHelpWindow();
	}
}

void windows::MenuBar::drawEngineSettings(const ImVec2 window, bool* show)
{
	ImGui::BeginChild(merge(ICON_FA_INFO, " Engine Settings"), window, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove);
	Widgets::placeInCenter(merge(ICON_FA_INFO, " Engine Settings"));

	ImGui::Text("Dumper version: %s", EngineSettings::getDumperVersion().c_str());
	ImGui::Text("UE version: %s", EngineSettings::getEngineVersion().name.c_str());

	if (ImGui::ArrowButton("loglevel_btn_left", ImGuiDir_Left) && Logger::getLogLevel() > 0)
		Logger::setLogLevel(LogLevel::All);

	ImGui::SameLine();

	if (ImGui::ArrowButton("loglevel_btn_right", ImGuiDir_Right))
		Logger::setLogLevel(LogLevel::Normal);

	ImGui::SameLine();
	ImGui::Text("Log level: %d | %s", Logger::getLogLevel(), Logger::getLogLevelName().c_str());

	ImGui::BeginDisabled();
	ImGui::Text("FName settings");
	ImGui::Checkbox("USE_FNAME_ENCRYPTION", reinterpret_cast<bool*>(&EngineSettings::_USE_FNAME_ENCRYPTION));
	ImGui::Checkbox("WITH_CASE_PRESERVING_NAME", reinterpret_cast<bool*>(&EngineSettings::_WITH_CASE_PRESERVING_NAME));
	ImGui::Checkbox("BREAK_IF_INVALID_NAME", reinterpret_cast<bool*>(&EngineSettings::_BREAK_IF_INVALID_NAME));
	ImGui::EndDisabled();

	if (show)
	{
		ImGui::Dummy(ImVec2(ImGui::GetWindowSize().x / 2 - 65, 0));
		ImGui::SameLine();

		if (ImGui::Button("Exit", ImVec2(80, 40)))
			*show = false;
	}

	ImGui::EndChild();
}
