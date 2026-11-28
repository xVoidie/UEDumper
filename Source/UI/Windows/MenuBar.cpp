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
#include "Engine/Core/LayoutDetection.hpp"
#include "Memory/Memory.hpp"

namespace
{
	bool layoutInput(const char* label, int& value, const bool hexadecimal, bool& saveNeeded)
	{
		ImGui::TableNextColumn();
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(label);

		ImGui::TableNextColumn();
		ImGui::SetNextItemWidth(90);
		ImGui::PushID(label);

		const bool changed = ImGui::InputScalar("##value", ImGuiDataType_S32, &value, nullptr, nullptr, hexadecimal ? "%X" : "%d",
		                                        hexadecimal ? ImGuiInputTextFlags_CharsHexadecimal : ImGuiInputTextFlags_CharsDecimal);
		saveNeeded |= ImGui::IsItemDeactivatedAfterEdit();

		ImGui::PopID();
		return changed;
	}

	bool layoutCheckbox(const char* label, bool& value, bool& saveNeeded)
	{
		ImGui::TableNextColumn();
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(label);

		ImGui::TableNextColumn();
		ImGui::PushID(label);

		const bool changed = ImGui::Checkbox("##value", &value);
		saveNeeded |= changed;

		ImGui::PopID();
		return changed;
	}
}

void windows::MenuBar::renderHelpWindow()
{
	const ImVec2 bigWindow = Window::getSize();
	ImGui::PushStyleVar(ImGuiStyleVar_WindowTitleAlign, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowFocus();
	ImGui::Begin("Help", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove);
	ImGui::SetWindowSize(ImVec2(1000, 760), ImGuiCond_Once);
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
	constexpr auto childSize = ImVec2(983, 480);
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

	const int previousVersion = EngineSettings::_UE_VERSION;

	if (drawEngineOptions())
	{
		LayoutDetection::onEngineOptionsChanged(EngineSettings::_UE_VERSION != previousVersion);
		UnrealLayout::build();
		saveNeeded = true;
	}

	drawLayoutOptions(saveNeeded);

	ImGui::EndDisabled();

	drawOffsetOptions(engineLocked, saveNeeded);

	if (saveNeeded)
		EngineSettings::saveUserSettings();

	const auto settingsPath = EngineSettings::getUserSettingsPath();

	ImGui::TextColored(Theme::Colors::grayedOut, "Saved to %s next to the executable", settingsPath.filename().string().c_str());
	ImGui::SetItemTooltip("%s", settingsPath.string().c_str());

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

void windows::MenuBar::drawLayoutOptions(bool& saveNeeded)
{
	ImGui::SeparatorText("Memory layout");

	ImGui::BeginDisabled(Memory::getStatus() != Memory::MemoryStatus::loaded);

	if (ImGui::Button(ICON_FA_MAGNIFYING_GLASS " Detect now"))
		LayoutDetection::run();

	ImGui::SetItemTooltip("Detects the layouts marked for auto-detection from the loaded game");
	ImGui::EndDisabled();

	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::grayedOut);
	ImGui::TextWrapped("%s", LayoutDetection::getLastSummary().c_str());
	ImGui::PopStyleColor();

	auto& names = EngineSettings::_NAME_POOL_LAYOUT;

	if (ImGui::TreeNode("Name pool"))
	{
		saveNeeded |= ImGui::Checkbox("Auto-detect when the game loads##names", &EngineSettings::_AUTO_DETECT_NAME_LAYOUT);

		bool edited = false;

		if (ImGui::BeginTable("NamePoolLayout", 4, ImGuiTableFlags_SizingFixedFit))
		{
			if (EngineSettings::_UE_VERSION < UE_4_23)
			{
				edited |= layoutInput("Name offset", names.legacyNameOffset, true, saveNeeded);
			}
			else
			{
				edited |= layoutInput("Blocks offset", names.blocksOffset, true, saveNeeded);
				edited |= layoutInput("Header offset", names.entryHeaderOffset, true, saveNeeded);
				edited |= layoutInput("Length shift", names.lengthShift, false, saveNeeded);
				edited |= layoutInput("Entry stride", names.entryStride, false, saveNeeded);
				edited |= layoutInput("Block bits", names.blockBits, false, saveNeeded);
			}

			ImGui::EndTable();
		}

		if (ImGui::Button("Use version defaults##names"))
		{
			names = EngineSettings::defaultNamePoolLayout();
			edited = true;
			saveNeeded = true;
		}

		if (edited)
		{
			names.blocksOffset = std::max(names.blocksOffset, 0);
			names.entryHeaderOffset = std::max(names.entryHeaderOffset, 0);
			names.lengthShift = std::clamp(names.lengthShift, 0, 15);
			names.entryStride = std::clamp(names.entryStride, 1, 16);
			names.blockBits = std::clamp(names.blockBits, 1, 30);
			names.legacyNameOffset = std::max(names.legacyNameOffset, 0);

			EngineSettings::_AUTO_DETECT_NAME_LAYOUT = false;
		}

		ImGui::TreePop();
	}

	auto& objects = EngineSettings::_OBJECT_ARRAY_LAYOUT;

	if (ImGui::TreeNode("Object array"))
	{
		saveNeeded |= ImGui::Checkbox("Auto-detect when the game loads##objects", &EngineSettings::_AUTO_DETECT_OBJECT_LAYOUT);

		bool edited = false;

		if (ImGui::BeginTable("ObjectArrayLayout", 4, ImGuiTableFlags_SizingFixedFit))
		{
			edited |= layoutCheckbox("Chunked", objects.chunked, saveNeeded);
			edited |= layoutInput("Objects offset", objects.objectsOffset, true, saveNeeded);
			edited |= layoutInput("NumElements offset", objects.numElementsOffset, true, saveNeeded);
			edited |= layoutInput("MaxElements offset", objects.maxElementsOffset, true, saveNeeded);

			if (objects.chunked)
			{
				edited |= layoutInput("NumChunks offset", objects.numChunksOffset, true, saveNeeded);
				edited |= layoutInput("MaxChunks offset", objects.maxChunksOffset, true, saveNeeded);
				edited |= layoutInput("Elements per chunk", objects.elementsPerChunk, true, saveNeeded);
			}

			edited |= layoutInput("Item stride", objects.itemStride, true, saveNeeded);
			edited |= layoutInput("UObject* offset", objects.objectPointerOffset, true, saveNeeded);
			edited |= layoutCheckbox("Packed items", objects.packedItems, saveNeeded);

			ImGui::EndTable();
		}

		if (ImGui::Button("Use version defaults##objects"))
		{
			objects = EngineSettings::defaultObjectArrayLayout();
			edited = true;
			saveNeeded = true;
		}

		if (edited)
		{
			objects.objectsOffset = std::max(objects.objectsOffset, 0);
			objects.elementsPerChunk = std::max(objects.elementsPerChunk, 1);
			objects.itemStride = std::max(objects.itemStride, objects.packedItems ? 16 : 8);
			objects.objectPointerOffset = std::clamp(objects.objectPointerOffset, 0, objects.itemStride - 8);

			EngineSettings::_AUTO_DETECT_OBJECT_LAYOUT = false;
		}

		ImGui::TreePop();
	}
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
