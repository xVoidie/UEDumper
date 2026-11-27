#include "UI/Windows/PackageViewerWindow.hpp"
#include "Common/Logger.hpp"
#include "UI/Windows/LogWindow.hpp"
#include "Engine/Core/EngineCore.hpp"
#include "UI/Theme.hpp"
#include "UI/Widgets.hpp"
#include "UI/Platform/Window.hpp"
#include "UI/Assets/IconsFontAwesome.hpp"
#include "UI/Textures.hpp"

void windows::PackageViewerWindow::renderSubTypes(const fieldType& type, bool inChild)
{
	if (inChild)
	{
		ImGui::BeginChild(std::string("##childitemwindow" + type.name + std::to_string(reinterpret_cast<uint64_t>(&type.name))).c_str(), ImVec2(370, 37), false, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
	}

	if (ImGui::Button(std::string(type.name + "##" + std::to_string(reinterpret_cast<intptr_t>(&type.name))).c_str()))
	{
		if (!openTabFromCName(type.name))
		{
			Logger::log(LogLevel::Warning, "PACKAGEVIEWER", "Object %s not found!", type.name.c_str());
		}
	}
	Widgets::sameLineEx(0);
	ImGui::TextColored(Theme::Colors::white, "<");
	Widgets::sameLineEx(0);

	for (int j = 0; j < type.subTypes.size(); j++)
	{
		auto& subType = type.subTypes[j];
		if (subType.clickable)
		{
			if (ImGui::Button(std::string(subType.name + "##" + std::to_string(reinterpret_cast<intptr_t>(&subType.name))).c_str()) && !openTabFromCName(subType.name))
			{
				Logger::log(LogLevel::Warning, "PACKAGEVIEWER", "Object %s not found!", subType.name.c_str());
			}
			Widgets::sameLineEx(0);
			if (type.subTypes[j].propertyType == PropertyType::ObjectProperty || type.subTypes[j].propertyType == PropertyType::ClassProperty)
			{
				ImGui::TextColored(Theme::Colors::white, "*");
				Widgets::sameLineEx(0);
			}
		}
		else
		{
			Widgets::sameLineEx(0);
			ImGui::TextColored(Theme::Colors::varTypeBlue, subType.name.c_str());
			Widgets::sameLineEx(0);
		}

		if (j < type.subTypes.size() - 1)
		{
			Widgets::sameLineEx(0);
			ImGui::TextColored(Theme::Colors::white, ",");
			Widgets::sameLineEx(2);
		}
	}

	ImGui::TextColored(Theme::Colors::white, ">");

	if (inChild)
		ImGui::EndChild();
}

void windows::PackageViewerWindow::renderClassOrStruct(PackageTab* tab, EngineStructs::Struct& struc)
{
	if (ImGui::Button(std::string(std::string(ICON_FA_CLIPBOARD) + "##" + std::to_string(reinterpret_cast<intptr_t>(&struc.memoryAddress))).c_str()))
	{
		char address[30];
		Platform::formatTo(address, "0x%llX", struc.memoryAddress);
		Widgets::copyToClipboard(std::string(address));
		Logger::log(LogLevel::Info, "PACKAGEVIEWER", "Copied address to clipboard!");
	}
	ImGui::SameLine();

	ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::commentGreen);
	ImGui::Text("Memory address: 0x%p", struc.memoryAddress);
	if (struc.isClass)
		ImGui::Text("Class index: %d", struc.owningVectorIndex);
	else
		ImGui::Text("Struct index: %d", struc.owningVectorIndex);
	ImGui::Text("Size: 0x%04X (0x%06X - 0x%06X (0x%06X))", struc.size - struc.getInheritedSize(), struc.getInheritedSize(), struc.size, struc.maxSize);
	ImGui::Text("Name: %s", struc.fullName.c_str());
	ImGui::PopStyleColor();

	if (ImGui::IsItemHovered())
	{
		ImGui::BeginTooltip();
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
		ImGui::TextUnformatted(struc.fullName.c_str());
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}

	if (struc.inherited)
	{
		ImGui::TextColored(Theme::Colors::commentGreen, "Inheritance: ");
		ImGui::SameLine();

		ImGui::BeginChild(std::string("##childstrucwindow" + struc.fullName).c_str(), ImVec2(1000, 50), false, ImGuiWindowFlags_HorizontalScrollbar);
		for (int i = 0; i < struc.supers.size(); i++)
		{
			if (ImGui::Button(std::string(struc.supers[i]->cppName + "##" + std::to_string(i) + struc.cppName).c_str()))
			{
				openTabFromCName(struc.supers[i]->cppName);
			}
			if (i < struc.supers.size() - 1)
			{
				ImGui::SameLine();
				ImGui::Text(">");
				ImGui::SameLine();
			}
		}
		ImGui::EndChild();
	}
	else
	{
		ImGui::Dummy(ImVec2(30, 30));
	}

	ImGui::TextColored(Theme::Colors::varTypeBlue, struc.isClass ? "class " : "struct ");
	ImGui::SameLine();
	ImGui::TextColored(Theme::Colors::classGreen, struc.cppName.c_str());
	if (struc.inherited)
	{
		ImGui::SameLine();
		ImGui::Text(":");
		ImGui::SameLine();
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_BorderShadow, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);
		if (ImGui::Button(std::string(struc.supers[0]->cppName + "##" + std::to_string(reinterpret_cast<intptr_t>(&struc.supers[0]))).c_str()))
		{
			openTabFromCName(struc.supers[0]->cppName);
		}
		ImGui::PopStyleColor(6);
	}

	for (int i = 0; i < struc.cookedMembers.size(); i++)
	{
		const auto member = struc.getMemberForIndex(i);
		if (member->missed || member->userEdited)
		{
			if (ImGui::Button(merge(ICON_FA_PENCIL, std::string("##" + std::to_string(reinterpret_cast<intptr_t>(&member->missed))))))
			{
				EditWindow::pushEdit(&struc, member);
			}
			ImGui::SameLine();
		}

		ImGui::SetCursorPosX(50);
		if (!member->type.clickable)
			ImGui::TextColored(Theme::Colors::varTypeBlue, member->type.name.c_str());
		else
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_BorderShadow, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_Text, member->type.propertyType != PropertyType::EnumProperty ? Theme::Colors::classGreen : Theme::Colors::numberGreen);

			if (member->type.subTypes.size() > 0)
			{
				renderSubTypes(member->type, true);
			}
			else
			{
				bool clicked = false;
				if (ImGui::Button(std::string(member->type.name + "##" + std::to_string(reinterpret_cast<intptr_t>(&member->type.name))).c_str()))
					clicked = true;

				if (member->type.propertyType == PropertyType::ObjectProperty || member->type.propertyType == PropertyType::ClassProperty)
				{
					Widgets::sameLineEx(0);
					ImGui::TextColored(Theme::Colors::white, "*");
				}

				if (clicked && !openTabFromCName(member->type.name))
					Logger::log(LogLevel::Warning, "PACKAGEVIEWER", "Object %s not found!", member->type.name.c_str());
			}
			ImGui::PopStyleColor(6);
		}
		ImGui::SameLine();
		constexpr auto nameOffset = 440;
		ImGui::SetCursorPosX(nameOffset);
		ImGui::TextColored(Theme::Colors::varPink, member->name.length() > 48 ? "%.48s.." : "%s", member->name.c_str());
		auto toLower = [&](const std::string& st)
		{
			std::string s;
			for (const char c : st)
			{
				s += std::tolower(c);
			}
			return s;
		};
		ImGui::SameLine();
		std::string obj = std::string(tab->objectBuf);
		if (tab->findObject >= PackageTab::findState::FS_highlight && strcmp(toLower(member->name).c_str(), toLower(obj).c_str()) == 0)
		{
			const float posX = ImGui::GetCursorPosX();
			const float posY = ImGui::GetCursorPosY() + ImGui::GetFontSize() + 6 - ImGui::GetScrollY() + 80;
			if (tab->findObject == PackageTab::findState::FS_hard)
			{
				ImGui::SetScrollFromPosY(posY);

				tab->findObject = PackageTab::findState::FS_highlight;
			}

			ImGui::GetWindowDrawList()->AddRectFilled(
			    ImVec2(ImGui::GetWindowPos().x + nameOffset, posY),
			    ImVec2(ImGui::GetWindowPos().x + posX - 3, posY + ImGui::GetFontSize() + 5),
			    ImGui::GetColorU32(Theme::colToVec(179, 59, 0, 100)));
		}

		if (ImGui::IsItemHovered() && member->name.length() > 48)
		{
			ImGui::BeginTooltip();
			ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
			std::string st = member->name;
			if (member->isBit)
				st += " : 1";
			ImGui::TextUnformatted(st.c_str());
			ImGui::PopTextWrapPos();
			ImGui::EndTooltip();
		}
		if (member->isBit)
		{
			ImGui::Text(":");
			ImGui::SameLine();
			ImGui::TextColored(Theme::Colors::numberGreen, "1");
		}

		ImGui::SameLine();
		ImGui::SetCursorPosX(960);
		if (member->isBit)
			ImGui::TextColored(Theme::Colors::commentGreen, "0x%04X:%d", member->offset, member->bitOffset);
		else
			ImGui::TextColored(Theme::Colors::commentGreen, "0x%04X", member->offset);
		ImGui::SameLine();
		ImGui::SetCursorPosX(1050);
		ImGui::TextColored(Theme::Colors::commentGreen, "(0x%04X)", member->size);
		if (member->type.subTypes.size() > 0)
		{
			ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 7);
		}
	}
}

void windows::PackageViewerWindow::renderEnum(const EngineStructs::Enum& enu)
{
	if (ImGui::Button(std::string(std::string(ICON_FA_CLIPBOARD) + "##" + std::to_string(reinterpret_cast<intptr_t>(&enu.memoryAddress))).c_str()))
	{
		char address[30];
		Platform::formatTo(address, "0x%llX", enu.memoryAddress);
		Widgets::copyToClipboard(std::string(address));
		Logger::log(LogLevel::Info, "PACKAGEVIEWER", "Copied address to clipboard!");
	}
	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::commentGreen);
	ImGui::Text("Memory address: 0x%p", enu.memoryAddress);
	ImGui::Text("Enum index: %d", enu.owningVectorIndex);

	ImGui::Text("Items: %d", enu.members.size());
	ImGui::Text("Name: %s", enu.fullName.c_str());
	ImGui::PopStyleColor();
	if (ImGui::IsItemHovered())
	{
		ImGui::BeginTooltip();
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
		ImGui::TextUnformatted(enu.fullName.c_str());
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}
	ImGui::TextColored(Theme::Colors::varTypeBlue, "enum ");
	ImGui::SameLine();
	ImGui::TextColored(Theme::Colors::classGreen, enu.cppName.c_str());
	ImGui::SameLine();
	ImGui::Text(":");
	ImGui::SameLine();
	ImGui::TextColored(Theme::Colors::numberGreen, enu.type.c_str());
	for (int i = 0; i < enu.members.size(); i++)
	{
		ImGui::SetCursorPosX(50);
		ImGui::TextColored(Theme::Colors::numberGreen, enu.members[i].first.c_str());
		ImGui::SameLine();
		ImGui::SetCursorPosX(650);
		ImGui::Text("=");
		ImGui::SameLine();
		ImGui::TextColored(Theme::Colors::numberGreen, "%d", enu.members[i].second);
	}
}

void windows::PackageViewerWindow::renderFunction(const EngineStructs::Function& func)
{
	auto copyToClipBoard = [&](uint64_t address)
	{
		if (ImGui::Button(std::string(std::string(ICON_FA_CLIPBOARD) + "##" + std::to_string(address)).c_str()))
		{
			char addressBuf[30];
			Platform::formatTo(addressBuf, "0x%llX", address);
			Widgets::copyToClipboard(std::string(addressBuf));
			Logger::log(LogLevel::Info, "PACKAGEVIEWER", "Copied address to clipboard!");
		}
	};

	copyToClipBoard(reinterpret_cast<uint64_t>(&func.memoryAddress));
	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::commentGreen);
	ImGui::Text("Memory address: 0x%p", func.memoryAddress);
	ImGui::Text("Function index: %d", func.owningVectorIndex);
	ImGui::PopStyleColor();
	copyToClipBoard(func.binaryOffset);
	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::commentGreen);
	ImGui::Text("Function offset in the Binary: 0x%06llX", func.binaryOffset);
	ImGui::Text("Name: %s", func.fullName.c_str());
	ImGui::PopStyleColor();
	if (ImGui::IsItemHovered())
	{
		ImGui::BeginTooltip();
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
		ImGui::TextUnformatted(func.fullName.c_str());
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}
	ImGui::TextColored(Theme::Colors::varBlue, "Flags: %s", func.functionFlags.c_str());
	ImGui::Dummy(ImVec2(30, 30));

	if (func.returnType.clickable)
	{
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_BorderShadow, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);

		ImGui::SetCursorPosY(ImGui::GetCursorPosY() - 3);
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() - 5);

		if (ImGui::Button(std::string(func.returnType.name + "##" + std::to_string(reinterpret_cast<intptr_t>(&func.returnType.name))).c_str()))
		{
			if (!openTabFromCName(func.returnType.name))
				Logger::log(LogLevel::Warning, "PACKAGEVIEWER", "Type %s not found!", func.returnType.name.c_str());
		}
		ImGui::PopStyleColor(6);
	}
	else
		ImGui::TextColored(Theme::Colors::varTypeBlue, func.returnType.name.c_str());

	ImGui::SameLine();
	ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
	ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0));
	ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0, 0, 0));
	ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
	ImGui::PushStyleColor(ImGuiCol_BorderShadow, ImVec4(0, 0, 0, 0));
	ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);

	if (ImGui::Button(std::string(func.owningStruct->cppName + "##" + std::to_string(reinterpret_cast<intptr_t>(&func.owningStruct->cppName))).c_str()))
	{
		if (!openTabFromCName(func.owningStruct->cppName))
			Logger::log(LogLevel::Warning, "PACKAGEVIEWER", "Type %s not found!", func.owningStruct->cppName.c_str());
	}
	ImGui::PopStyleColor(6);

	Widgets::sameLineEx(0);
	ImGui::TextColored(Theme::Colors::bracketGray, "::");
	Widgets::sameLineEx(0);
	ImGui::TextColored(Theme::Colors::functionYellow, func.cppName.c_str());
	Widgets::sameLineEx(0);
	ImGui::TextColored(Theme::Colors::bracketGray, "(");

	Widgets::sameLineEx(0);
	for (int i = 0; i < func.params.size(); i++)
	{
		if (ImGui::GetCursorPosX() > ImGui::GetWindowSize().x - 250)
		{
			ImGui::Dummy({ 0, 0 });
			ImGui::SetCursorPosX(150);
		}

		if (std::get<0>(func.params.at(i)).clickable)
		{
			ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_BorderShadow, ImVec4(0, 0, 0, 0));
			ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);

			if (std::get<0>(func.params.at(i)).subTypes.size() > 0)
			{
				renderSubTypes(std::get<0>(func.params.at(i)), false);
				Widgets::sameLineEx(0);
			}

			else
			{
				if (ImGui::Button(std::string(std::get<0>(func.params.at(i)).name + "##" + std::to_string(reinterpret_cast<intptr_t>(&std::get<0>(func.params.at(i)).name))).c_str()))
				{
					if (!openTabFromCName(std::get<0>(func.params.at(i)).name))
						Logger::log(LogLevel::Warning, "PACKAGEVIEWER", "Param type %s not found!", std::get<0>(func.params.at(i)).name.c_str());
				}
				Widgets::sameLineEx(0);
			}

			ImGui::PopStyleColor(6);
		}
		else
		{
			ImGui::TextColored(Theme::Colors::varTypeBlue, std::get<0>(func.params.at(i)).name.c_str());
			Widgets::sameLineEx(0);
		}

		if (std::get<3>(func.params.at(i)) > 1)
		{
			ImGui::TextColored(Theme::Colors::paramGray, "*");
			ImGui::SameLine();
		}
		else if (std::get<2>(func.params.at(i)) & EPropertyFlags::CPF_OutParm)
		{
			ImGui::TextColored(Theme::Colors::paramGray, "&");
			ImGui::SameLine();
		}
		else
			ImGui::SameLine();

		if (i < func.params.size() - 1)
			ImGui::TextColored(Theme::Colors::paramGray, "%s, ", std::get<1>(func.params.at(i)).c_str());
		else
			ImGui::TextColored(Theme::Colors::paramGray, std::get<1>(func.params.at(i)).c_str());
		Widgets::sameLineEx(-2);
	}
	ImGui::TextColored(Theme::Colors::bracketGray, ")");
}

void windows::PackageViewerWindow::setOpenTabsClosed()
{
}

void windows::PackageViewerWindow::updateNavBar(NavigationTab& navtab, void* itemSelected, ObjectInfo::ObjectType typeSelected)
{
	const auto currentTab = navtab.tabIndex[navtab.currentVecIndex];
	if (currentTab.first == itemSelected && currentTab.second == typeSelected)
		return;

	while (navtab.tabIndex.size() > navtab.currentVecIndex + 1)
	{
		navtab.tabIndex.pop_back();
	}

	navtab.tabIndex.push_back(std::pair(itemSelected, typeSelected));
	navtab.currentVecIndex++;
}

bool windows::PackageViewerWindow::openTabFromCName(const std::string& name)
{
	const auto info = EngineCore::getInfoOfObject(name);
	if (!info || !info->valid)
		return false;

	createTab(info->target, info->type);
	return true;
}

void windows::PackageViewerWindow::topmostCallback()
{
}

windows::PackageViewerWindow::PackageViewerWindow()
{
}

void windows::PackageViewerWindow::renderTabs()
{
	bool showing = false;
	for (int currentTab = 0; currentTab < Tabs.size(); currentTab++)
	{
		auto package = Tabs[currentTab].packageSelected;

		if (ImGui::BeginTabItem(package->packageName.c_str(), &Tabs[currentTab].open, Tabs[currentTab].focus ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None))
		{
			showing = true;

			ImGui::BeginDisabled(Tabs[currentTab].navTab.currentVecIndex < 1 ? true : false);
			if (ImGui::ArrowButton("navtab_btn_left", ImGuiDir_Left))
			{
				Tabs[currentTab].navTab.currentVecIndex--;
				Tabs[currentTab].itemSelected = Tabs[currentTab].navTab.tabIndex[Tabs[currentTab].navTab.currentVecIndex].first;
				Tabs[currentTab].typeSelected = Tabs[currentTab].navTab.tabIndex[Tabs[currentTab].navTab.currentVecIndex].second;
			}
			ImGui::SameLine();
			ImGui::EndDisabled();
			ImGui::BeginDisabled(Tabs[currentTab].navTab.currentVecIndex >= Tabs[currentTab].navTab.tabIndex.size() - 1 ? true : false);
			if (ImGui::ArrowButton("navtab_btn_right", ImGuiDir_Right))
			{
				Tabs[currentTab].navTab.currentVecIndex++;
				Tabs[currentTab].itemSelected = Tabs[currentTab].navTab.tabIndex[Tabs[currentTab].navTab.currentVecIndex].first;
				Tabs[currentTab].typeSelected = Tabs[currentTab].navTab.tabIndex[Tabs[currentTab].navTab.currentVecIndex].second;
			}
			ImGui::EndDisabled();
			ImGui::SameLine();
			const auto packageTextPosY = ImGui::GetCursorPosY();
			ImGui::TextColored(Theme::Colors::packagePurple, "Package %s", package->packageName.c_str());

			ImGui::SameLine();
			ImGui::SetCursorPosX(ImGui::GetWindowSize().x - 730);
			ImGui::PushItemWidth(278);

			ImGui::BeginDisabled(Tabs[currentTab].typeSelected != ObjectInfo::OI_Class && Tabs[currentTab].typeSelected != ObjectInfo::OI_Struct);
			std::string beforeTest = std::string(Tabs[currentTab].objectBuf);

			if (ImGui::InputTextWithHint("##CNameSearchBox", "Search...", Tabs[currentTab].objectBuf, sizeof(Tabs[currentTab].objectBuf) - 1, ImGuiInputTextFlags_EnterReturnsTrue))
			{
				Tabs[currentTab].findObject = PackageTab::findState::FS_hard;
			}

			if (Tabs[currentTab].findObject == PackageTab::findState::FS_highlight && strcmp(beforeTest.c_str(), std::string(Tabs[currentTab].objectBuf).c_str()) != 0)
			{
				Tabs[currentTab].findObject = PackageTab::findState::FS_none;
			}
			ImGui::SameLine();
			if (ImGui::Button(ICON_FA_MAGNIFYING_GLASS))
			{
				Tabs[currentTab].findObject = PackageTab::findState::FS_hard;
			}
			ImGui::EndDisabled();
			ImGui::PopItemWidth();
			ImGui::BeginChild(std::string("tabchildviewer" + package->packageName).c_str(), ImVec2(ImGui::GetWindowSize().x - 420, ImGui::GetWindowSize().y - 85), true);

			ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, { 0, 0 });

			if (!Tabs[currentTab].itemSelected)
			{
				auto addSpacing = [&]
				{
					ImGui::Dummy(ImVec2(30, 40));
					ImGui::Separator();
				};

				if (Tabs[currentTab].typeSelected == ObjectInfo::OI_Struct)
				{
					for (auto& struc : package->structs)
					{
						renderClassOrStruct(&Tabs[currentTab], struc);
						addSpacing();
					}
				}

				if (Tabs[currentTab].typeSelected == ObjectInfo::OI_Class)
				{
					for (auto& struc : package->classes)
					{
						renderClassOrStruct(&Tabs[currentTab], struc);
						addSpacing();
					}
				}

				if (Tabs[currentTab].typeSelected == ObjectInfo::OI_Enum)
				{
					for (const auto& enu : package->enums)
					{
						renderEnum(enu);
						addSpacing();
					}
				}
				if (Tabs[currentTab].typeSelected == ObjectInfo::OI_Function)
				{
					for (const auto& func : package->functions)
					{
						renderFunction(*func);
						addSpacing();
					}
				}
			}
			else
			{
				if (Tabs[currentTab].typeSelected == ObjectInfo::ObjectType::OI_Class)
					renderClassOrStruct(&Tabs[currentTab], *static_cast<EngineStructs::Struct*>(Tabs[currentTab].itemSelected));

				if (Tabs[currentTab].typeSelected == ObjectInfo::ObjectType::OI_Struct)
					renderClassOrStruct(&Tabs[currentTab], *static_cast<EngineStructs::Struct*>(Tabs[currentTab].itemSelected));

				if (Tabs[currentTab].typeSelected == ObjectInfo::ObjectType::OI_Function)
					renderFunction(*static_cast<EngineStructs::Function*>(Tabs[currentTab].itemSelected));

				if (Tabs[currentTab].typeSelected == ObjectInfo::ObjectType::OI_Enum)
					renderEnum(*static_cast<EngineStructs::Enum*>(Tabs[currentTab].itemSelected));
			}
			ImGui::PopStyleVar();
			ImGui::EndChild();
			ImGui::SameLine();
			ImGui::SetCursorPosY(packageTextPosY);
			ImGui::BeginChild("packageContentsChild", ImVec2(400, ImGui::GetWindowSize().y - 50), true);

			auto renderItemRange = [&](int& range, int maxCount) mutable
			{
				if (ImGui::ArrowButton("itemselect_btn_left", ImGuiDir_Left) && range >= 100)
					range -= 100;
				ImGui::SameLine();
				if (ImGui::ArrowButton("itemselect_btn_right", ImGuiDir_Right) && range + 100 < maxCount)
					range += 100;
				ImGui::SameLine();
				ImGui::Text("Items %d-%d of %d", range, range + 99 > maxCount ? maxCount : range + 99, maxCount);
			};

			auto renderStructorClass = [&](bool isClass)
			{
				auto& dataVector = isClass ? package->classes : package->structs;
				const ObjectInfo::ObjectType type = isClass ? ObjectInfo::ObjectType::OI_Class : ObjectInfo::ObjectType::OI_Struct;
				auto& itemRange = isClass ? Tabs[currentTab].itemRange_C : Tabs[currentTab].itemRange_S;
				renderItemRange(itemRange, dataVector.size());

				if (ImGui::BeginListBox(std::string("##packageContentslistbox" + package->packageName).c_str(), ImVec2(ImGui::GetWindowSize().x - 20, ImGui::GetWindowSize().y - 85)))
				{
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::varPink);
					if (ImGui::Selectable(isClass ? "Show all Classes" : "Show all Structs"))
					{
						Tabs[currentTab].itemSelected = nullptr;
						Tabs[currentTab].typeSelected = type;
					}
					ImGui::PopStyleColor();

					for (int j = itemRange; j < dataVector.size() && j < itemRange + 99; j++)
					{
						const bool is_selected = (Tabs[currentTab].itemSelected == &dataVector[j] && Tabs[currentTab].typeSelected == type);
						ImGui::PushStyleColor(ImGuiCol_Text, dataVector.at(j).cookedMembers.size() > 0 ? Theme::Colors::white : Theme::Colors::grayedOut);
						if (ImGui::Selectable(dataVector.at(j).cppName.c_str(), is_selected))
						{
							Tabs[currentTab].itemSelected = &dataVector[j];
							Tabs[currentTab].typeSelected = type;
							updateNavBar(Tabs[currentTab].navTab, &dataVector[j], Tabs[currentTab].typeSelected);
						}
						ImGui::PopStyleColor();
						if (is_selected && ImGui::IsItemHovered())
						{
							ImGui::BeginTooltip();
							ImGui::Text(dataVector.at(j).cppName.c_str());
							ImGui::EndTooltip();
						}
					}
					ImGui::EndListBox();
				}
			};

			auto renderFunctions = [&](bool unused)
			{
				renderItemRange(Tabs[currentTab].itemRange_F, package->functions.size());

				if (ImGui::BeginListBox(std::string("##packageContentslistbox" + package->packageName).c_str(), ImVec2(ImGui::GetWindowSize().x - 20, ImGui::GetWindowSize().y - 85)))
				{
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::varPink);
					if (ImGui::Selectable("Show all Functions"))
					{
						Tabs[currentTab].itemSelected = nullptr;
						Tabs[currentTab].typeSelected = ObjectInfo::ObjectType::OI_Function;
					}
					ImGui::PopStyleColor();

					for (int j = Tabs[currentTab].itemRange_F; j < package->combinedStructsAndClasses.size() && j < Tabs[currentTab].itemRange_F + 99; j++)
					{
						auto& struc = package->combinedStructsAndClasses[j];

						if (struc->functions.size() == 0)
							continue;

						ImGui::Selectable(std::string("##" + struc->cppName + " functions").c_str(), false, ImGuiSelectableFlags_Disabled);
						ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);
						ImGui::SameLine();
						ImGui::Text(struc->cppName.c_str());
						ImGui::PopStyleColor();

						for (auto& func : struc->functions)
						{
							const bool is_selected = (Tabs[currentTab].itemSelected == &func && Tabs[currentTab].typeSelected == ObjectInfo::ObjectType::OI_Function);
							ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::green);
							if (ImGui::Selectable(std::string(std::string(ICON_FA_ANGLES_RIGHT) + "##" + func.cppName).c_str(), is_selected))
							{
								Tabs[currentTab].itemSelected = &func;
								Tabs[currentTab].typeSelected = ObjectInfo::ObjectType::OI_Function;
								updateNavBar(Tabs[currentTab].navTab, &func, Tabs[currentTab].typeSelected);
							}
							ImGui::PopStyleColor();
							ImGui::SameLine();
							ImGui::Text(func.cppName.c_str());
							if (is_selected && ImGui::IsItemHovered())
							{
								ImGui::BeginTooltip();
								ImGui::Text(std::string(struc->cppName + "::" + func.cppName).c_str());
								ImGui::EndTooltip();
							}
						}
					}
					ImGui::EndListBox();
				}
			};

			auto renderEnums = [&](bool unused)
			{
				renderItemRange(Tabs[currentTab].itemRange_E, package->enums.size());

				if (ImGui::BeginListBox(std::string("##packageContentslistbox" + package->packageName).c_str(), ImVec2(ImGui::GetWindowSize().x - 20, ImGui::GetWindowSize().y - 85)))
				{
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::varPink);
					if (ImGui::Selectable("Show all Enums"))
					{
						Tabs[currentTab].itemSelected = nullptr;
						Tabs[currentTab].typeSelected = ObjectInfo::ObjectType::OI_Enum;
					}
					ImGui::PopStyleColor();

					for (int j = Tabs[currentTab].itemRange_E; j < package->enums.size() && j < Tabs[currentTab].itemRange_E + 99; j++)
					{
						auto& enu = package->enums[j];
						const bool is_selected = (Tabs[currentTab].itemSelected == &enu && Tabs[currentTab].typeSelected == ObjectInfo::ObjectType::OI_Enum);
						if (ImGui::Selectable(enu.cppName.c_str(), is_selected))
						{
							Tabs[currentTab].itemSelected = &enu;
							Tabs[currentTab].typeSelected = ObjectInfo::ObjectType::OI_Enum;
							updateNavBar(Tabs[currentTab].navTab, &enu, Tabs[currentTab].typeSelected);
						}
						if (is_selected && ImGui::IsItemHovered())
						{
							ImGui::BeginTooltip();
							ImGui::Text(enu.cppName.c_str());
							ImGui::EndTooltip();
						}
					}
					ImGui::EndListBox();
				}
			};

			if (ImGui::BeginTabBar("PackageContentsTabBar"))
			{
				auto beginTab = [&](const char* str, const ImVec4& col, bool focus, const std::function<void(bool)>& func, bool param = false)
				{
					ImGui::PushStyleColor(ImGuiCol_Text, col);
					if (ImGui::BeginTabItem(str, nullptr, focus ? ImGuiTabItemFlags_SetSelected : ImGuiTabItemFlags_None))
					{
						ImGui::PopStyleColor();
						func(param);

						ImGui::EndTabItem();
					}
					else
						ImGui::PopStyleColor();
				};

				beginTab("Structs##PackageContentsTabBar", Theme::Colors::red, Tabs[currentTab].focus && Tabs[currentTab].typeSelected == ObjectInfo::OI_Struct, renderStructorClass, false);
				beginTab("Classes##PackageContentsTabBar", Theme::Colors::classOrange, Tabs[currentTab].focus && Tabs[currentTab].typeSelected == ObjectInfo::OI_Class, renderStructorClass, true);
				beginTab("Functions##PackageContentsTabBar", Theme::Colors::yellow, Tabs[currentTab].focus && Tabs[currentTab].typeSelected == ObjectInfo::OI_Function, renderFunctions);
				beginTab("Enums##PackageContentsTabBar", Theme::Colors::enumBlue, Tabs[currentTab].focus && Tabs[currentTab].typeSelected == ObjectInfo::OI_Enum, renderEnums);

				ImGui::EndTabBar();
			}

			ImGui::EndChild();
			ImGui::EndTabItem();

			if (Tabs[currentTab].focus)
			{
				Tabs[currentTab].focus = false;
			}
		}
	}
	if (Tabs.size() == 0 || !showing)
	{
		ImGui::Dummy(ImVec2(10, 70));
		ImGui::ImageWithBg(Textures::get("logo"), ImVec2(400, 400), ImVec2(0, 0), ImVec2(1, 1), ImVec4(0, 0, 0, 0), ImVec4(1, 1, 1, 0.6f));
		ImGui::SameLine();
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() - 30);
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 360);

		ImGui::TextColored(Theme::Colors::grayedOut, "UE Dumper by Spuckwaffel. Select a Package to get started.");
	}
}

bool windows::PackageViewerWindow::render()
{
	if (alreadyCompleted) return true;

	ImGui::SameLine();
	ImGui::BeginChild("PackageViewerChild", ImVec2(ImGui::GetWindowSize().x - 350, ImGui::GetWindowSize().y - LogWindow::getLogWindowYSize() - 40), true, ImGuiWindowFlags_NoScrollbar);

	if (ImGui::BeginTabBar("PackageTabtab", ImGuiTabBarFlags_Reorderable))
	{
		renderTabs();
		ImGui::EndTabBar();
	}
	ImGui::EndChild();

	EditWindow::renderEdits();

	return false;
}

void windows::PackageViewerWindow::createTab(void* typeSt, const ObjectInfo::ObjectType type)
{
	EngineStructs::Package* package = nullptr;
	if (type == ObjectInfo::ObjectType::OI_Struct || type == ObjectInfo::ObjectType::OI_Class)
	{
		const auto st = static_cast<EngineStructs::Struct*>(typeSt);
		package = st->owningPackage;
	}

	else if (type == ObjectInfo::ObjectType::OI_Function)
		package = static_cast<EngineStructs::Function*>(typeSt)->owningStruct->owningPackage;
	else if (type == ObjectInfo::ObjectType::OI_Enum)
		package = static_cast<EngineStructs::Enum*>(typeSt)->owningPackage;

	if (!package)
		return;

	for (auto& tab : Tabs)
	{
		if (tab.packageSelected == package)
		{
			tab.itemSelected = typeSt;
			tab.focus = true;
			tab.open = true;
			tab.typeSelected = type;
			updateNavBar(tab.navTab, typeSt, type);

			return;
		}
	}

	PackageTab t{};
	t.packageSelected = package;
	t.itemSelected = typeSt;
	t.focus = true;
	t.open = true;
	t.navTab.currentVecIndex = 0;
	t.typeSelected = type;
	t.navTab.tabIndex.push_back(std::pair(typeSt, type));
	Tabs.push_back(t);
}

bool windows::EditWindow::overrideStruct(std::vector<NewType>& newTypes, char* buf)
{
	bool success = false;

	std::vector<EngineStructs::Member> members;
	for (int j = 0; j < newTypes.size(); j++)
	{
		EngineStructs::Member member;
		const auto& newType = newTypes[j];
		member.name = std::string(newType.name);
		member.isBit = newType.bitOffset > 0;
		member.bitOffset = newType.bitOffset;
		member.userEdited = true;
		member.offset = newType.offset;
		member.size = newType.size;
		member.missed = false;
		fieldType t;
		t.clickable = newType.clickable;
		t.name = std::string(newType.propertyName);
		t.propertyType = getPropertyTypeFromString(std::string(newType.propertyType));
		if (t.propertyType == PropertyType::Unknown)
		{
			sprintf(buf, "Invalid PropertyType for element %d!", j);
			success = false;
			break;
		}

		if (newType.bHas1Subtype)
		{
			fieldType t1;
			t1.clickable = newType.clickable1;
			t1.name = std::string(newType.propertyName1);
			t1.propertyType = getPropertyTypeFromString(std::string(newType.propertyType1));
			if (t1.propertyType == PropertyType::Unknown)
			{
				sprintf(buf, "Invalid subtype 1 PropertyType for element %d!", j);
				success = false;
				break;
			}
			t.subTypes.push_back(t1);
			if (newType.bHas2Subtypes)
			{
				fieldType t2;
				t2.clickable = newType.clickable2;
				t2.name = std::string(newType.propertyName2);
				t2.propertyType = getPropertyTypeFromString(std::string(newType.propertyType2));
				if (t2.propertyType == PropertyType::Unknown)
				{
					sprintf(buf, "Invalid subtype 2 PropertyType for element %d!", j);
					success = false;
					break;
				}
				t.subTypes.push_back(t1);
			}
		}
		member.type = t;
		members.push_back(member);
		success = true;
	}
	if (success)
	{
		Logger::log(LogLevel::Info, "PACKAGEVIEWER", "Updating Struct!");
		EngineCore::runtimeOverrideStructMembers(edit.editStruct, members);
		return true;
	}
	return false;
}

void windows::EditWindow::renderEditField()
{
	static bool useSubtypes = false;
	static bool use2Subtypes = false;
	static std::vector<NewType> newTypes;
	static char errorMsg[100] = { 0 };

	const ImVec2 bigWindow = Window::getSize();
	ImGui::PushStyleVar(ImGuiStyleVar_WindowTitleAlign, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowFocus();
	ImGui::Begin("Edit Field", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_HorizontalScrollbar);
	ImGui::PopStyleVar();

	ImGui::SetWindowSize(ImVec2(1500, 700));
	const ImVec2 smallWindow = ImGui::GetWindowSize();
	ImGui::SetWindowPos(ImVec2(bigWindow.x / 2 - smallWindow.x / 2, bigWindow.y / 2 - smallWindow.y / 2));
	ImGui::Text("You can fix the class in the editor, however using StructDefinitions.h is better. If you dont use any subtype, leave it empty.");
	ImGui::Text("Do not add unknown member bytes, they get automatically added");
	ImGui::Text("If you are unsure about any column or what name to give, please look at StructDefinitions.h as a reference.");
	ImGui::Text("Offset and size field require a hexadecimal number.");
	ImGui::TextColored(Theme::Colors::classOrange,
	                   "You are currently overriding the member %s at offset 0x%llX with a size of 0x%X bytes!", edit.editMember->name.c_str(), edit.editMember->offset, edit.editMember->size);

	if (ImGui::Button("Add new Member"))
	{
		newTypes.push_back(NewType());
	}
	ImGui::SameLine();

	if (ImGui::Checkbox("Use Subtypes##CB", &useSubtypes))
	{
		if (!useSubtypes)
			use2Subtypes = false;
	}
	if (useSubtypes)
	{
		ImGui::SameLine();
		ImGui::Checkbox("Use 2 Subtypes##CB", &use2Subtypes);
	}

	int columns = 7;
	if (useSubtypes)
		columns += 4;
	if (use2Subtypes)
		columns += 4;

	if (!ImGui::BeginTable("renderEditsTable", columns, ImGuiTableFlags_ScrollX | ImGuiTableFlags_Resizable | ImGuiTableFlags_Borders, ImVec2(1480, 400)))
	{
		ImGui::End();
		return;
	}

	ImGui::TableSetupColumn("Clickable##EditsTable", 0, 90);
	ImGui::TableSetupColumn("PropertyType##EditsTable", 0, 150);
	ImGui::TableSetupColumn("PropertyName##EditsTable", 0, 150);
	if (useSubtypes)
	{
		ImGui::TableSetupColumn("Subtype 1##1EditsTable", 0, 90);
		ImGui::TableSetupColumn("Clickable##1EditsTable", 0, 90);
		ImGui::TableSetupColumn("PropertyType##1EditsTable", 0, 140);
		ImGui::TableSetupColumn("PropertyName##1EditsTable", 0, 140);
		if (use2Subtypes)
		{
			ImGui::TableSetupColumn("Subtype 2##1EditsTable", 0, 90);
			ImGui::TableSetupColumn("Clickable##2EditsTable", 0, 90);
			ImGui::TableSetupColumn("PropertyType##2EditsTable", 0, 140);
			ImGui::TableSetupColumn("PropertyName##2EditsTable", 0, 140);
		}
	}
	ImGui::TableSetupColumn("Member name##EditsTable", 0, 140);
	ImGui::TableSetupColumn("Bit Offset##EditsTable", 0, 90);
	ImGui::TableSetupColumn("Offset##EditsTable", 0, 60);
	ImGui::TableSetupColumn("Size##EditsTable", 0, 60);
	ImGui::TableHeadersRow();

	for (int i = 0; i < newTypes.size(); i++)
	{
		auto& newType = newTypes[i];
		ImGui::TableNextRow();
		ImGui::TableNextColumn();
		ImGui::Checkbox(std::string("##bcliclable1Cb:" + std::to_string(i)).c_str(), &newType.clickable);
		ImGui::TableNextColumn();

		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputTextWithHint(std::string("##PropertyType1ITWH:" + std::to_string(i)).c_str(), "ObjectProperty", newType.propertyType, sizeof(newType.propertyType));

		ImGui::TableNextColumn();
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputTextWithHint(std::string("##PropertyName1ITWH:" + std::to_string(i)).c_str(), "UObject", newType.propertyName, sizeof(newType.propertyName));

		if (useSubtypes)
		{
			ImGui::TableNextColumn();
			if (ImGui::Checkbox(std::string("##bSubtype1Cb:" + std::to_string(i)).c_str(), &newType.bHas1Subtype))
			{
				if (!newType.bHas1Subtype)
					newType.bHas2Subtypes = false;
			}
			ImGui::BeginDisabled(!newType.bHas1Subtype);
			ImGui::TableNextColumn();
			ImGui::Checkbox(std::string("##bcliclable2Cb:" + std::to_string(i)).c_str(), &newType.clickable1);
			ImGui::TableNextColumn();
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputTextWithHint(std::string("##PropertyType2ITWH:" + std::to_string(i)).c_str(), "ObjectProperty", newType.propertyType1, sizeof(newType.propertyType1));
			ImGui::TableNextColumn();
			ImGui::SetNextItemWidth(-FLT_MIN);
			ImGui::InputTextWithHint(std::string("##PropertyName2ITWH:" + std::to_string(i)).c_str(), "UClass", newType.propertyName1, sizeof(newType.propertyName1));

			if (use2Subtypes)
			{
				ImGui::TableNextColumn();
				ImGui::Checkbox(std::string("##bSubtype2Cb:" + std::to_string(i)).c_str(), &newType.bHas2Subtypes);
				ImGui::BeginDisabled(!newType.bHas2Subtypes);
				ImGui::TableNextColumn();
				ImGui::Checkbox(std::string("##bcliclable3Cb:" + std::to_string(i)).c_str(), &newType.clickable2);
				ImGui::TableNextColumn();
				ImGui::SetNextItemWidth(-FLT_MIN);
				ImGui::InputTextWithHint(std::string("##PropertyType3ITWH:" + std::to_string(i)).c_str(), "NameProperty", newType.propertyType2, sizeof(newType.propertyType2));
				ImGui::TableNextColumn();
				ImGui::SetNextItemWidth(-FLT_MIN);
				ImGui::InputTextWithHint(std::string("##PropertyName3ITWH:" + std::to_string(i)).c_str(), "FName", newType.propertyName2, sizeof(newType.propertyName2));
				ImGui::EndDisabled();
			}
			ImGui::EndDisabled();
		}
		ImGui::TableNextColumn();
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputTextWithHint(std::string("##VarName1ITWH:" + std::to_string(i)).c_str(), "CoolName", newType.name, sizeof(newType.name));
		ImGui::TableNextColumn();
		ImGui::PushItemWidth(40);
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::DragInt(std::string("##BitOffsetDI" + std::to_string(i)).c_str(), &newType.bitOffset, 1, 0, 7);
		ImGui::PopItemWidth();
		ImGui::TableNextColumn();
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputInt(std::string("##Offset1ITWH:" + std::to_string(i)).c_str(), &newType.offset, 0, 100, ImGuiInputTextFlags_CharsHexadecimal);
		ImGui::TableNextColumn();
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputInt(std::string("##size1ITWH:" + std::to_string(i)).c_str(), &newType.size, 0, 100, ImGuiInputTextFlags_CharsHexadecimal);
	}

	ImGui::EndTable();

	ImGui::TextColored(Theme::Colors::red, errorMsg);
	ImGui::Dummy(ImVec2(smallWindow.x / 2 - 95, 10));
	ImGui::SameLine();
	if (ImGui::Button("Set changes") && overrideStruct(newTypes, errorMsg))
	{
		useSubtypes = false;
		use2Subtypes = false;
		newTypes.clear();
		memset(errorMsg, 0, 100);
		edit.bRenderEdits = false;
	}
	ImGui::SameLine();
	if (ImGui::Button("Cancel"))
	{
		useSubtypes = false;
		use2Subtypes = false;
		newTypes.clear();
		memset(errorMsg, 0, 100);
		edit.bRenderEdits = false;
	}
	ImGui::End();
}

void windows::EditWindow::renderEditBit()
{
	static char tempNewNameBuf[100] = { 0 };
	static char errorMsg[100] = { 0 };
	static bool isBool = true;

	const ImVec2 bigWindow = Window::getSize();
	ImGui::PushStyleVar(ImGuiStyleVar_WindowTitleAlign, ImVec2(0.5f, 0.5f));
	ImGui::SetNextWindowFocus();
	ImGui::Begin("Edit Bitfield", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_HorizontalScrollbar);
	ImGui::PopStyleVar();

	ImGui::SetWindowSize(ImVec2(220, 200));

	const ImVec2 smallWindow = ImGui::GetWindowSize();
	ImGui::SetWindowPos(ImVec2(bigWindow.x / 2 - smallWindow.x / 2, bigWindow.y / 2 - smallWindow.y / 2));
	ImGui::Text("Change name to:");
	ImGui::Checkbox("is bool?##EditWindow::renderEditBit", &isBool);
	ImGui::PushItemWidth(200);
	ImGui::InputTextWithHint("##editfieldHelper", edit.editMember->name.c_str(), tempNewNameBuf, 50);
	ImGui::PopItemWidth();

	ImGui::TextColored(Theme::Colors::red, errorMsg);
	if (ImGui::Button("Set changes"))
	{
		if (strlen(tempNewNameBuf) == 0)
		{
			Platform::formatTo(errorMsg, "Enter a valid name!");
		}
		else
		{
			edit.bRenderEdits = false;
			edit.editMember->missed = false;
			edit.editMember->name = std::string(tempNewNameBuf);
			edit.editMember->userEdited = true;
			edit.editMember->type.name = isBool ? "bool" : "unsigned char";

			Logger::log(LogLevel::Info, "PACKAGEVIEWER", "Named unknown object to %s!", tempNewNameBuf);
			memset(tempNewNameBuf, 0, sizeof(tempNewNameBuf));
			memset(errorMsg, 0, 100);
		}
	}
	ImGui::SameLine();
	if (ImGui::Button("Cancel"))
	{
		memset(errorMsg, 0, 100);
		memset(errorMsg, 0, 100);
		edit.bRenderEdits = false;
	}

	ImGui::End();
}

windows::EditWindow::editStruc windows::EditWindow::edit{};

windows::EditWindow::EditWindow()
{
}

void windows::EditWindow::pushEdit(EngineStructs::Struct* struc, EngineStructs::Member* member)
{
	if (edit.bRenderEdits)
		return;
	edit.bRenderEdits = true;

	edit.editMember = member;
	edit.editStruct = struc;
}

void windows::EditWindow::renderEdits()
{
	if (!edit.bRenderEdits || !edit.editMember || !edit.editStruct)
		return;

	if (edit.editMember->isBit)
	{
		renderEditBit();
		return;
	}
	renderEditField();
}
