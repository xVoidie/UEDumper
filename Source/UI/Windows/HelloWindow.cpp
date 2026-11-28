#include "UI/Windows/HelloWindow.hpp"

#include "UI/Theme.hpp"
#include "UI/Widgets.hpp"
#include "UI/Platform/Window.hpp"
#include "UI/Textures.hpp"
#include "Settings/EngineSettings.hpp"
#include "UI/Assets/IconsFontAwesome.hpp"
#include "Memory/Memory.hpp"
#include "Engine/Core/LayoutDetection.hpp"
#include "Engine/Core/EngineCore.hpp"
#include "Config/Offsets.hpp"
#include "Common/Logger.hpp"
#include "UI/Windows/MenuBar.hpp"

#include <algorithm>
#include <cctype>
#include <compare>
#include <string>
#include <string_view>
#include <vector>

namespace
{
	constexpr auto processPickerPopup = "Running processes";

	std::vector<Driver::RunningProcess> runningProcesses;
	char processFilter[64] = { 0 };
	bool processesNeedSort = false;

	std::weak_ordering compareIgnoreCase(const std::string_view left, const std::string_view right)
	{
		return std::lexicographical_compare_three_way(left.begin(), left.end(), right.begin(), right.end(), [](const unsigned char leftCharacter, const unsigned char rightCharacter)
		                                              { return std::tolower(leftCharacter) <=> std::tolower(rightCharacter); });
	}

	bool containsIgnoreCase(const std::string_view text, const std::string_view part)
	{
		const auto match = std::ranges::search(text, part, [](const unsigned char textCharacter, const unsigned char partCharacter)
		                                       { return std::tolower(textCharacter) == std::tolower(partCharacter); });

		return !match.empty();
	}

	bool matchesFilter(const Driver::RunningProcess& process, const std::string_view filter)
	{
		if (filter.empty())
			return true;

		return containsIgnoreCase(process.name, filter) || containsIgnoreCase(process.mainThreadName, filter) || std::to_string(process.processId).starts_with(filter);
	}

	void refreshProcesses()
	{
		runningProcesses = Memory::getRunningProcesses();
		processesNeedSort = true;
	}

	void sortProcesses(const ImGuiTableColumnSortSpecs& sortSpecs)
	{
		const bool ascending = sortSpecs.SortDirection == ImGuiSortDirection_Ascending;

		std::ranges::stable_sort(runningProcesses, [&](const Driver::RunningProcess& left, const Driver::RunningProcess& right)
		                         {
			                         const auto ordering = [&]() -> std::weak_ordering
			                         {
				                         switch (sortSpecs.ColumnIndex)
				                         {
					                         case 1: return left.processId <=> right.processId;
					                         case 2: return left.threadCount <=> right.threadCount;
					                         case 3: return compareIgnoreCase(left.mainThreadName, right.mainThreadName);
					                         default: return compareIgnoreCase(left.name, right.name);
				                         }
			                         }();

			                         return ascending ? ordering < 0 : ordering > 0; });
	}

	bool renderProcessPicker(Driver::RunningProcess& chosenProcess)
	{
		ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(UEDUMPER_LINUX ? 760.0f : 520.0f, 480.0f), ImGuiCond_Appearing);

		if (!ImGui::BeginPopupModal(processPickerPopup, nullptr, ImGuiWindowFlags_NoSavedSettings))
			return false;

		if (ImGui::IsWindowAppearing())
		{
			processFilter[0] = '\0';
			refreshProcesses();
			ImGui::SetKeyboardFocusHere();
		}

		ImGui::SetNextItemWidth(-ImGui::CalcTextSize(ICON_FA_ARROWS_ROTATE " Refresh").x - ImGui::GetStyle().FramePadding.x * 2 - ImGui::GetStyle().ItemSpacing.x);
		ImGui::InputTextWithHint("##processFilter", UEDUMPER_LINUX ? "Filter by name, main thread or PID" : "Filter by name or PID", processFilter, sizeof(processFilter));
		ImGui::SameLine();

		if (ImGui::Button(ICON_FA_ARROWS_ROTATE " Refresh"))
			refreshProcesses();

		constexpr int columnCount = UEDUMPER_LINUX ? 4 : 2;
		constexpr ImGuiTableFlags tableFlags = ImGuiTableFlags_ScrollY | ImGuiTableFlags_RowBg | ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_Resizable | ImGuiTableFlags_Sortable | ImGuiTableFlags_SizingStretchProp;

		bool chosen = false;
		int shownCount = 0;

		if (ImGui::BeginTable("RunningProcessesTable", columnCount, tableFlags, ImVec2(0, -ImGui::GetFrameHeightWithSpacing())))
		{
			ImGui::TableSetupScrollFreeze(0, 1);
			ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_WidthStretch, 3.0f);
			ImGui::TableSetupColumn("PID", ImGuiTableColumnFlags_WidthFixed, 80.0f);

#if UEDUMPER_LINUX
			ImGui::TableSetupColumn("Threads", ImGuiTableColumnFlags_WidthFixed, 85.0f);
			ImGui::TableSetupColumn("Main Thread Name", ImGuiTableColumnFlags_WidthStretch, 2.0f);
#endif

			ImGui::TableHeadersRow();

			ImGuiTableSortSpecs* sortSpecs = ImGui::TableGetSortSpecs();
			if (sortSpecs && sortSpecs->SpecsCount > 0 && (sortSpecs->SpecsDirty || processesNeedSort))
			{
				sortProcesses(sortSpecs->Specs[0]);
				sortSpecs->SpecsDirty = false;
				processesNeedSort = false;
			}

			for (const auto& process : runningProcesses)
			{
				if (!matchesFilter(process, processFilter))
					continue;

				shownCount++;

				ImGui::TableNextRow();
				ImGui::TableNextColumn();
				ImGui::PushID(process.processId);

				if (ImGui::Selectable(process.name.c_str(), false, ImGuiSelectableFlags_SpanAllColumns))
				{
					chosenProcess = process;
					chosen = true;
				}

				ImGui::PopID();

				ImGui::TableNextColumn();
				ImGui::Text("%d", process.processId);

#if UEDUMPER_LINUX
				ImGui::TableNextColumn();
				ImGui::Text("%d", process.threadCount);

				ImGui::TableNextColumn();
				ImGui::TextUnformatted(process.mainThreadName.c_str());
#endif
			}

			ImGui::EndTable();
		}

		const float closeButtonWidth = ImGui::CalcTextSize("Close").x + ImGui::GetStyle().FramePadding.x * 2;

		ImGui::AlignTextToFramePadding();
		ImGui::TextColored(Theme::Colors::grayedOut, "%d of %zu processes", shownCount, runningProcesses.size());
		ImGui::SameLine();
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - closeButtonWidth);

		if (ImGui::Button("Close") || ImGui::IsKeyPressed(ImGuiKey_Escape) || chosen)
			ImGui::CloseCurrentPopup();

		ImGui::EndPopup();
		return chosen;
	}
}

windows::HelloWindow::HelloWindow()
{
}

bool windows::HelloWindow::render()
{
	if (alreadyCompleted) return true;

	const auto offsets = EngineCore::getOffsets();

	const bool offsetsConfigured = std::ranges::none_of(offsets,
	                                                    [](const Offset& offset)
	                                                    {
		                                                    return offset.offset == SHOW_README_IF_OFFSETS_ARE_VALUE;
	                                                    });
	const bool versionConfigured = EngineSettings::_UE_VERSION != UE_NOT_SET;
	const bool bUserKnowsWhatTheyAreDoing = offsetsConfigured && versionConfigured;

	static bool loggedMissingSettings = false;
	if (!bUserKnowsWhatTheyAreDoing && !loggedMissingSettings)
	{
		if (!offsetsConfigured)
			Logger::log(LogLevel::Error, "OFFSETS", "ERROR: Offsets were not changed. Set them in the engine settings or read the README.");

		if (!versionConfigured)
			Logger::log(LogLevel::Error, "UE VERSION", "ERROR: UE Version not set. Set it in the engine settings or read the README.");

		loggedMissingSettings = true;
	}

	static char processName[100] = { 0 };
	static char projectName[50] = { 0 };
	static char errorText[100] = { 0 };
	static bool showEngineInfos = false;
	static bool createdDir = false;
	static bool ProcessIDInsteadOfName = false;
	static bool PIDInHex = true;

	const ImVec2 bigWindow = Window::getSize();

	if (!showEngineInfos)
	{
		constexpr auto childSize = ImVec2(750, 300);
		ImGui::SetCursorPos(ImVec2(bigWindow.x / 2 - childSize.x / 2, bigWindow.y / 2 - childSize.y / 2));

		ImGui::BeginChild("NewProjectChild", childSize, true, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoScrollWithMouse);
		Widgets::placeInCenter("New project");

		ImGui::SameLine();
		ImGui::SetCursorPosX(710);
		if (ImGui::Button(ICON_FA_GEAR))
			showEngineInfos = true;

		ImGui::SetCursorPosY(40);
		ImGui::Image(Textures::get("logo"), ImVec2(230, 230));
		ImGui::SameLine();
		float posX = ImGui::GetCursorPosX();
		ImGui::Dummy({ 0, 0 });
		ImGui::SetCursorPos(ImVec2(ImGui::GetCursorPosX() + 10, ImGui::GetCursorPosY() - 10));
		ImGui::TextColored(Theme::Colors::grayedOut, "%22s", EngineSettings::getDumperVersion().c_str());
		ImGui::SetCursorPos({ posX, 35 });
		ImGui::BeginChild("NewProjectChild", ImVec2(520, 280), false, ImGuiWindowFlags_NoScrollWithMouse);

		if (!bUserKnowsWhatTheyAreDoing)
		{
			ImGui::SetCursorPosY(70);
			ImGui::TextColored(Theme::Colors::white, "Hi there! Looks like you're new to this tool.");
			ImGui::TextColored(Theme::Colors::red, "The tool DOES NOT WORK OUT OF THE BOX!");
			ImGui::TextColored(Theme::Colors::white, "Set the engine version and offsets with the gear button above,");
			ImGui::TextColored(Theme::Colors::white, "or read the included README.md file to proceed.");
			ImGui::EndChild();
			ImGui::EndChild();
			return false;
		}

		ImGui::PushItemWidth(373);
		ImGui::Dummy(ImVec2(0, 20));
		ImGui::Text("Enter a project name (at least 5 characters)");
		ImGui::InputTextWithHint("##projectNameInput", "Fortnite 5.0.1", projectName, sizeof(projectName));
		ImGui::SameLine();

		if (!createdDir && (ImGui::Button(merge(ICON_FA_FOLDER, " Create##createProject")) && strlen(projectName) > 4))
		{
			createdDir = EngineSettings::setProjectName(projectName);
			if (!createdDir)
				Platform::formatTo(errorText, "Error creating folder! Either the project already exists or you used an invalid name.");
			else
				memset(errorText, 0, sizeof(errorText));
		}
		else if (createdDir)
		{
			ImGui::Text("Created!");
		}

		ImGui::PopItemWidth();

		if (ProcessIDInsteadOfName)
		{
			ImGui::PushItemWidth(250);
			if (PIDInHex)
				ImGui::Text("Enter running UE Game PID (hex)");
			else
				ImGui::Text("Enter running UE Game PID (decimal)");

			ImGui::InputTextWithHint("##gameNameInput", PIDInHex ? "123ABC" : "123456", processName, sizeof(processName), PIDInHex ? ImGuiInputTextFlags_CharsHexadecimal : ImGuiInputTextFlags_CharsHexadecimal);
			ImGui::PopItemWidth();
			ImGui::SameLine();
			ImGui::BeginDisabled(Memory::getStatus() == Memory::MemoryStatus::loaded);
			if (ImGui::Button(PIDInHex ? "DEC" : "HEX"))
				PIDInHex = !PIDInHex;

			ImGui::SameLine();
			if (ImGui::Button("Name"))
				ProcessIDInsteadOfName = false;

			ImGui::SameLine();

			if (ImGui::Button(ICON_FA_LIST "##ListProcesses"))
				ImGui::OpenPopup(processPickerPopup);

			ImGui::SetItemTooltip("Pick from running processes");
			ImGui::EndDisabled();

			auto sPID = std::string(processName);
			if (sPID.empty())
				sPID = "0";

			const int PID = std::stoi(sPID, nullptr, PIDInHex ? 16 : 10);

			ImGui::SameLine();

			if (Memory::getStatus() == Memory::MemoryStatus::loaded)
				ImGui::Text("Loaded!");

			else if (ImGui::Button(merge(ICON_FA_MAGNIFYING_GLASS, " Find##FindProcess")))
			{
				if (Memory::load(PID) == Memory::success)
					LayoutDetection::run();
			}
		}

		else
		{
			ImGui::PushItemWidth(320);
			ImGui::Text("Enter running UE Game name");
			ImGui::InputTextWithHint("##gameNameInput", "UEGame-Win64-Shipping.exe", processName, sizeof(processName));
			ImGui::PopItemWidth();
			ImGui::SameLine();

			ImGui::BeginDisabled(Memory::getStatus() == Memory::MemoryStatus::loaded);

			if (ImGui::Button("PID"))
				ProcessIDInsteadOfName = true;

			ImGui::SameLine();

			if (ImGui::Button(ICON_FA_LIST "##ListProcesses"))
				ImGui::OpenPopup(processPickerPopup);

			ImGui::SetItemTooltip("Pick from running processes");
			ImGui::EndDisabled();

			ImGui::SameLine();

			if (Memory::getStatus() == Memory::MemoryStatus::loaded)
				ImGui::Text("Loaded!");

			else if (ImGui::Button(merge(ICON_FA_MAGNIFYING_GLASS, " Find##FindProcess")))
			{
				if (Memory::load(std::string(processName)) == Memory::success)
					LayoutDetection::run();
			}
		}

		Driver::RunningProcess chosenProcess;

		if (renderProcessPicker(chosenProcess))
		{
			Platform::formatTo(processName, "%s", chosenProcess.name.c_str());
			ProcessIDInsteadOfName = false;

			if (Memory::load(chosenProcess.processId) == Memory::success)
				LayoutDetection::run();
		}

		ImGui::Spacing();

		if (strlen(errorText) > 0)
		{
			ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classOrange);
			ImGui::TextWrapped(errorText);
			ImGui::PopStyleColor();
		}

		if (Memory::getStatus() == Memory::MemoryStatus::loaded)
		{
			ImGui::Text("Process ID: 0x%05X", Memory::getProcessID());
			ImGui::Text("Base Address: 0x%p", Memory::getBaseAddress());
		}
		if (Memory::getStatus() == Memory::MemoryStatus::loaded && createdDir)
		{
			ImGui::SetCursorPosX(40);
			ImGui::SetCursorPosY(220);

			if (ImGui::Button(merge(ICON_FA_ROCKET, " Dump Game"), ImVec2(180, 35)))
			{
				EngineSettings::setTargetApplicationName(processName);
				alreadyCompleted = true;
			}
		}
		ImGui::EndChild();
		ImGui::EndChild();
	}
	else
	{
		constexpr auto childSize = ImVec2(960, 720);
		ImGui::SetCursorPos(ImVec2(bigWindow.x / 2 - childSize.x / 2, bigWindow.y / 2 - childSize.y / 2));
		MenuBar::drawEngineSettings(childSize, &showEngineInfos);
	}

	return false;
}

bool windows::HelloWindow::isCompleted()
{
	return alreadyCompleted;
}

void windows::HelloWindow::setCompleted()
{
	alreadyCompleted = true;
}

void windows::HelloWindow::renderProjectPopup()
{
}
