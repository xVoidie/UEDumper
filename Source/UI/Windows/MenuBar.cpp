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
#include "Engine/Core/EngineCore.hpp"
#include "Engine/Unreal/UnrealLayout.hpp"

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
	ImGui::BeginChild(merge(ICON_FA_INFO, " Engine Settings"), window, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove);
	Widgets::placeInCenter(merge(ICON_FA_INFO, " Engine Settings"));

	ImGui::Text("Dumper version: %s", EngineSettings::getDumperVersion().c_str());

	if (ImGui::ArrowButton("loglevel_btn_left", ImGuiDir_Left) && Logger::getLogLevel() > 0)
		Logger::setLogLevel(LogLevel::All);

	ImGui::SameLine();

	if (ImGui::ArrowButton("loglevel_btn_right", ImGuiDir_Right))
		Logger::setLogLevel(LogLevel::Normal);

	ImGui::SameLine();
	ImGui::Text("Log level: %d | %s", Logger::getLogLevel(), Logger::getLogLevelName().c_str());

	const bool engineLocked = HelloWindow::isCompleted();
	if (engineLocked)
		ImGui::TextColored(Theme::Colors::grayedOut, "A project is open: the engine settings and dump offsets are locked.");

	bool saveNeeded = false;

	ImGui::BeginDisabled(engineLocked);

	if (drawEngineOptions())
	{
		UnrealLayout::build();
		saveNeeded = true;
	}

	ImGui::EndDisabled();

	drawOffsetOptions(engineLocked, saveNeeded);

	if (saveNeeded)
		EngineSettings::saveUserSettings();

	ImGui::TextColored(Theme::Colors::grayedOut, "Saved to %s", EngineSettings::getUserSettingsPath().string().c_str());

	if (show)
	{
		ImGui::Dummy(ImVec2(ImGui::GetWindowSize().x / 2 - 65, 0));
		ImGui::SameLine();

		if (ImGui::Button("Exit", ImVec2(80, 40)))
			*show = false;
	}

	ImGui::EndChild();
}

bool windows::MenuBar::drawEngineOptions()
{
	bool changed = false;

	ImGui::SeparatorText("Engine");

	ImGui::SetNextItemWidth(220);
	if (ImGui::BeginCombo("UE version", EngineSettings::getEngineVersion().name.c_str()))
	{
		for (int version = 0; version < static_cast<int>(std::size(EngineSettings::UEVersionNames)); version++)
		{
			const bool isSelected = EngineSettings::_UE_VERSION == version;

			if (ImGui::Selectable(EngineSettings::UEVersionNames[version], isSelected) && !isSelected)
			{
				EngineSettings::_UE_VERSION = version;
				changed = true;
			}

			if (isSelected)
				ImGui::SetItemDefaultFocus();
		}

		ImGui::EndCombo();
	}

	const auto version = EngineSettings::_UE_VERSION;

	std::vector<std::pair<const char*, int*>> macros{
		{ "USE_FNAME_ENCRYPTION", &EngineSettings::_USE_FNAME_ENCRYPTION },
		{ "WITH_CASE_PRESERVING_NAME", &EngineSettings::_WITH_CASE_PRESERVING_NAME },
		{ "BREAK_IF_INVALID_NAME", &EngineSettings::_BREAK_IF_INVALID_NAME },
		{ "UE_BLUEPRINT_EVENTGRAPH_FASTCALLS", &EngineSettings::_UE_BLUEPRINT_EVENTGRAPH_FASTCALLS },
	};

	if (version >= UE_5_01)
		macros.push_back({ "UE_FNAME_OUTLINE_NUMBER", &EngineSettings::_UE_FNAME_OUTLINE_NUMBER });

	if (version >= UE_4_22)
		macros.push_back({ "USTRUCT_FAST_ISCHILDOF_IMPL", &EngineSettings::_USTRUCT_FAST_ISCHILDOF_IMPL });

	if (version == UE_4_25)
		macros.push_back({ "USE_LOWERCASE_STRUCT", &EngineSettings::_USE_LOWERCASE_STRUCT });

	if (version >= UE_4_25)
	{
		macros.push_back({ "WITH_EDITORONLY_DATA", &EngineSettings::_WITH_EDITORONLY_DATA });
		macros.push_back({ "STATS", &EngineSettings::_STATS });
	}

	if (version >= UE_5_00)
		macros.push_back({ "WITH_LIVE_CODING", &EngineSettings::_WITH_LIVE_CODING });

	if (ImGui::BeginTable("EngineMacros", 2))
	{
		for (const auto& [label, value] : macros)
		{
			ImGui::TableNextColumn();

			bool enabled = *value != 0;
			if (ImGui::Checkbox(label, &enabled))
			{
				*value = enabled;
				changed = true;
			}
		}

		ImGui::EndTable();
	}

	if (version < UE_4_23)
	{
		ImGui::SetNextItemWidth(120);
		if (ImGui::InputScalar("GNAMES_POOL_OFFSET", ImGuiDataType_S32, &EngineSettings::_GNAMES_POOL_OFFSET, nullptr, nullptr, "%X", ImGuiInputTextFlags_CharsHexadecimal))
			changed = true;
	}

	const auto& layout = UnrealLayout::get();
	const bool usesFieldProperties = version >= UE_4_25;

	ImGui::TextColored(Theme::Colors::grayedOut, "%s layout: FName 0x%X, UObject 0x%X, UStruct 0x%X, %s 0x%X", UnrealLayout::getAbi() == UnrealLayout::Abi::Itanium ? "Itanium" : "MSVC",
	                   layout.Name.record.size, layout.Object.record.size, layout.Struct.record.size, usesFieldProperties ? "FProperty" : "UProperty",
	                   usesFieldProperties ? layout.FProperty.record.size : layout.Property.record.size);

	return changed;
}

void windows::MenuBar::drawOffsetOptions(const bool engineLocked, bool& saveNeeded)
{
	ImGui::SeparatorText("Offsets");

	auto offsets = EngineCore::getOffsets();
	bool changed = false;

	if (ImGui::BeginTable("EngineOffsets", 3, ImGuiTableFlags_SizingFixedFit))
	{
		for (auto& offset : offsets)
		{
			const bool isLocked = engineLocked && !(offset.flag & OFFSET_LIVE_EDITOR);

			ImGui::PushID(offset.name.c_str());
			ImGui::BeginDisabled(isLocked);

			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted(offset.name.c_str());

			ImGui::TableNextColumn();

			int mode = 0;
			if (offset.flag & OFFSET_SIGNATURE)
				mode = offset.flag & OFFSET_SIG_RVA ? 2 : 1;

			ImGui::SetNextItemWidth(190);
			if (ImGui::Combo("##mode", &mode, "Address (RVA)\0Signature\0Signature (RIP-relative)\0"))
			{
				constexpr int modeFlags[] = { OFFSET_ADDRESS, OFFSET_SINGNATURE_DIRECT, OFFSET_SIGNATURE_FOLLOW };

				offset.flag &= ~(OFFSET_ADDRESS | OFFSET_SIGNATURE | OFFSET_SIG_RVA | OFFSET_SIG_DIR);
				offset.flag |= modeFlags[mode];
				changed = true;
				saveNeeded = true;
			}

			ImGui::TableNextColumn();
			ImGui::SetNextItemWidth(260);

			if (mode == 0)
			{
				if (ImGui::InputScalar("##rva", ImGuiDataType_U64, &offset.offset, nullptr, nullptr, "%llX", ImGuiInputTextFlags_CharsHexadecimal))
					changed = true;

				saveNeeded |= ImGui::IsItemDeactivatedAfterEdit();
			}
			else
			{
				auto [patternInput, inserted] = patternInputs.try_emplace(offset.name);
				if (inserted)
					std::snprintf(patternInput->second.data(), patternInput->second.size(), "%s", offset.formatPattern().c_str());

				ImGui::InputTextWithHint("##pattern", "48 8B 05 ? ? ? ?", patternInput->second.data(), patternInput->second.size());

				if (ImGui::IsItemDeactivatedAfterEdit())
				{
					if (offset.parsePattern(patternInput->second.data()))
					{
						changed = true;
						saveNeeded = true;
					}
					else
					{
						Logger::log(LogLevel::Warning, "SETTINGS", "Invalid signature for %s. Use hex bytes and ? wildcards, e.g. 48 8B 05 ? ? ? ?", offset.name.c_str());
					}
				}
			}

			ImGui::EndDisabled();
			ImGui::PopID();
		}

		ImGui::EndTable();
	}

	if (changed)
		EngineCore::replaceOffsets(offsets);
}
