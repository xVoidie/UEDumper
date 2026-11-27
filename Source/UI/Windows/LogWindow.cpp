#include "Common/Logger.hpp"
#include "UI/Windows/LogWindow.hpp"
#include "Settings/EngineSettings.hpp"

#include "UI/Theme.hpp"
#include "UI/Widgets.hpp"
#include "UI/Platform/Window.hpp"

windows::LogWindow::LogWindow()
{
}

void windows::LogWindow::render()
{
	static int selectedLog = 0;
	static int selectedLogRange = 0;
	static int logRange = 100;
	static bool autoScroll = true;

	const int logSize = Logger::getEntryCount();
	const float BigWindowSizeY = ImGui::GetWindowSize().y;
	ImGui::SetCursorPosY(ImGui::GetWindowSize().y - logWindowYSize);
	ImGui::BeginChild("LogChild", ImVec2(ImGui::GetWindowSize().x - 15, logWindowYSize - 10), true, ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

	if (autoScroll)
	{
		selectedLogRange = logSize - logSize % logRange;
	}

	if (Widgets::doubleArrowButton("logselect_btn_fastleft", ImGuiDir_Left))
		selectedLogRange = 0;
	ImGui::SameLine();
	if (ImGui::ArrowButton("logselect_btn_left", ImGuiDir_Left) && selectedLogRange >= logRange)
		selectedLogRange -= logRange;
	ImGui::SameLine();
	if (ImGui::ArrowButton("logselect_btn_right", ImGuiDir_Right) && selectedLogRange + logRange < logSize)
		selectedLogRange += logRange;
	ImGui::SameLine();
	if (Widgets::doubleArrowButton("logselect_btn_fastright", ImGuiDir_Right))
	{
		while (selectedLogRange + logRange < logSize)
		{
			selectedLogRange += logRange;
		}
	}
	ImGui::SameLine();
	ImGui::Text("Showing Log %d-%d of %d", selectedLogRange, selectedLogRange + logRange - 1 > logSize ? logSize : selectedLogRange + logRange - 1, logSize);
	ImGui::SameLine();
	ImGui::Checkbox("Auto scroll", &autoScroll);
	ImGui::SameLine();
	ImGui::SetCursorPosX(ImGui::GetWindowSize().x / 2 - 30);
	float windowYPos = ImGui::GetWindowPos().y;
	if (Widgets::moveButton("logwindowmover", ImVec2(50, 30), &windowYPos))
	{
		logWindowYSize = BigWindowSizeY - windowYPos;

		if (logWindowYSize < 50)
			logWindowYSize = 50;

		else if (logWindowYSize > 600)
			logWindowYSize = 600;
	}
	ImGui::SameLine();

	ImGui::SetCursorPosX(ImGui::GetWindowSize().x - ImGui::CalcTextSize("Showing 999 logs").x - 80);

	if (ImGui::ArrowButton("logrange_btn_left", ImGuiDir_Left) && logRange >= 40)
		logRange -= 20;
	ImGui::SameLine();
	if (ImGui::ArrowButton("logrange_btn_right", ImGuiDir_Right) && logRange < 10000)
		logRange += 20;
	ImGui::SameLine();
	ImGui::Text("Showing %d logs", logRange);

	ImGui::PushFont(Theme::getConsoleFont(), 0.0f);

	if (ImGui::BeginListBox("##loglistbox", ImVec2(ImGui::GetWindowSize().x - 15, ImGui::GetWindowSize().y - 50)))
	{
		for (int i = selectedLogRange; i < logSize && i < selectedLogRange + logRange; i++)
		{
			const Logger::Entry log = Logger::getEntry(i);
			const bool is_selected = (selectedLog == i);

			const std::string line = std::format("{} {} {}", i, log.originAndTime, log.message);

			if (hasLogLevel(log.level, LogLevel::Warning))
				ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::yellow);
			else if (hasLogLevel(log.level, LogLevel::Error))
				ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::red);
			else
				ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_Text));

			if (ImGui::Selectable(line.c_str(), is_selected))
			{
				selectedLog = i;
			}

			if (is_selected && ImGui::IsItemHovered())
			{
				ImGui::BeginTooltip();
				ImGui::Text("%s", log.message.c_str());
				ImGui::EndTooltip();
			}
			ImGui::PopStyleColor();
		}

		if (oldSize != logSize)
		{
			ImGui::SetScrollHereY(1.0f);
			oldSize = logSize;
		}

		ImGui::EndListBox();
	}

	ImGui::PopFont();

	ImGui::EndChild();
}

void windows::LogWindow::renderEditPopup()
{
	if (ImGui::Button("Export Log"))
	{
		const auto path = EngineSettings::getWorkingDirectory() / "log.txt";

		if (Logger::exportToFile(path))
			Logger::log(LogLevel::Info, "LOGWINDOW", "Saved log to %s!", path.string().c_str());
		else
			Logger::log(LogLevel::Error, "LOGWINDOW", "Could not write %s!", path.string().c_str());
	}
}

float windows::LogWindow::getLogWindowYSize()
{
	return logWindowYSize;
}

void windows::LogWindow::topmostCallback()
{
}
