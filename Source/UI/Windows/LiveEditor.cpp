#include "UI/Windows/LiveEditor.hpp"

#include "Common/Logger.hpp"
#include "UI/Windows/LogWindow.hpp"
#include "Engine/Core/EngineCore.hpp"
#include "Engine/Live/LiveMemory.hpp"
#include "Engine/Unreal/UnrealClasses.hpp"
#include "UI/Theme.hpp"
#include "UI/Widgets.hpp"
#include "UI/Platform/Window.hpp"
#include "Engine/Live/StrucGraph.hpp"
#include "Memory/Memory.hpp"
#include "Config/Datatypes.hpp"

#include "UI/Assets/IconsFontAwesome.hpp"
#include "Engine/Core/ObjectsManager.hpp"

void windows::LiveEditor::renderAddAddress()
{
	auto isHex = [](const std::string& st)
	{
		for (const char c : st)
		{
			if (!isxdigit(c))
			{
				return false;
			}
		}

		return true;
	};

	ImGui::TextWrapped("Give your new inspector a name. The memory address has to be a UObject, otherwise the editor will not work");

	static char errorText[100] = { 0 };
	ImGui::PushItemWidth(200);
	ImGui::InputTextWithHint("Hex address##renderAddAddress", "0xSomeAddress", addAddressAddressValue, sizeof(addAddressAddressValue) - 1);
	ImGui::InputTextWithHint("Name##renderAddAddress", "World", addAddressNameValue, sizeof(addAddressNameValue) - 1);
	ImGui::PopItemWidth();
	ImGui::TextColored(Theme::Colors::classOrange, errorText);
	ImGui::Dummy(ImVec2(100, 0));
	ImGui::SameLine();
	if (ImGui::Button("Cancel##renderAddAddress", ImVec2(120, 30)))
	{
		memset(errorText, 0, sizeof(errorText));
		memset(addAddressNameValue, 0, sizeof(addAddressNameValue));
		memset(addAddressAddressValue, 0, sizeof(addAddressAddressValue));
		bRenderAddInspector = false;
	}
	ImGui::SameLine();

	ImGui::BeginDisabled(strlen(addAddressAddressValue) < 4 || strlen(addAddressNameValue) < 4 ? true : false);
	if (ImGui::Button("Add##renderAddAddress", ImVec2(120, 30)))
	{
		std::string st = std::string(addAddressAddressValue);
		if (st.find_first_of("x") == 1)
		{
			st = st.substr(2);
		}
		if (isHex(st))
		{
			EditorTab tab;
			tab.type = TabTypeAddress;
			tab.name = std::string(addAddressNameValue);
			tab.address = std::stoull(st, nullptr, 16);

			const std::string structName = Memory::read<UObject>(tab.address).getClass()->getCName();

			if (structName == "nil")
			{
				Platform::formatTo(errorText, "Getting UObject type failed!");
				ImGui::EndDisabled();
				return;
			}

			Logger::log(LogLevel::Debug, "LIVE", "Looking for %s...", structName.c_str());
			const auto info = EngineCore::getInfoOfObject(structName);
			if (!info || !info->valid)
			{
				Platform::formatTo(errorText, "Object not found in the packages!");
				ImGui::EndDisabled();
				return;
			}

			tab.struc = static_cast<EngineStructs::Struct*>(info->target);
			tab.isClass = info->type == ObjectInfo::OI_Class;

			tab.found = true;
			memset(errorText, 0, sizeof(errorText));
			LiveMemory::addNewBlock(tab.address, tab.struc->size);
			tabs.push_back(tab);
			bRenderAddInspector = false;
			ImGui::EndDisabled();
			memset(errorText, 0, sizeof(errorText));
			memset(addAddressNameValue, 0, sizeof(addAddressNameValue));
			memset(addAddressAddressValue, 0, sizeof(addAddressAddressValue));
			return;
		}
		Platform::formatTo(errorText, "Only hexadecimal characters supported!");
	}
	ImGui::EndDisabled();
}

void windows::LiveEditor::renderAddOffset()
{
	static char displayName[40] = "UWorld";
	static char errorText[100] = { 0 };
	static uint64_t address = 0;
	static uint64_t followAddress = 0;
	static bool checked = false;
	static bool once = false;

	ImGui::TextWrapped("Add a offset you added in Offset.h. Any Offset or sig requires to lead to a pointer that points "
	                   "to the UObject. e.g offset leads to 0x7FFF8001ABC where a pointer is pointing to 0x12333445C. Any time the "
	                   "pointer points to a different address, the live editor will update too.");

	std::vector<Offset> offsetsVec{};
	for (const auto& offset : EngineCore::getOffsets())
	{
		if (offset.flag & OFFSET_LIVE_EDITOR)
			offsetsVec.push_back(offset);
	}
	if (offsetsVec.size() == 0)
	{
		ImGui::TextColored(Theme::Colors::red, "You have no offsets deined that have the OFFSET_LIVE_EDITOR flag.");
		return;
	}

	static int selector = 0;
	auto check = [&]() mutable
	{
		address = EngineCore::getOffsetAddress(offsetsVec[selector]);

		if (!address)
		{
			Platform::formatTo(errorText, "The offset is 0!");
		}
		else
		{
			followAddress = Memory::read<uint64_t>(address);
			if (!followAddress)
				Platform::formatTo(errorText, "The address in the offset is 0!");
			else
				checked = true;
		}
	};

	if (!once)
	{
		once = true;
		check();
	}

	if (ImGui::BeginCombo(std::string("OffsetCombo##renderAddOffset").c_str(), selector >= 0 ? offsetsVec[selector].name.c_str() : ""))
	{
		for (int i = 0; i < offsetsVec.size(); ++i)
		{
			const bool isSelected = (selector == i);
			if (ImGui::Selectable(offsetsVec[i].name.c_str(), isSelected))
			{
				checked = false;
				selector = i;

				check();
			}
			if (isSelected)
			{
				ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}

	ImGui::InputTextWithHint("Display name", "UWorld", displayName, sizeof(displayName));

	if (address > 0)
		ImGui::Text("Offset leads to : 0x%llX", address);
	if (followAddress > 0)
		ImGui::Text("Pointer at offset pointing to: 0x%llX", followAddress);
	else
		ImGui::TextColored(Theme::Colors::classOrange, errorText);

	ImGui::Dummy(ImVec2(100, 0));
	ImGui::SameLine();
	if (ImGui::Button("Cancel##renderAddOffset", ImVec2(120, 30)))
	{
		bRenderAddInspector = false;
		memset(errorText, 0, sizeof(errorText));
		memset(displayName, 0, sizeof(displayName));
		address = 0;
		followAddress = 0;
		checked = false;
		once = false;
	}
	ImGui::SameLine();
	ImGui::BeginDisabled(address == 0 || followAddress == 0 || !checked);
	if (ImGui::Button("Add##renderAddOffset", ImVec2(120, 30)))
	{
		EditorTab tab;
		tab.type = TabTypeOffset;
		tab.name = std::string(displayName);
		tab.address = address;

		if (Memory::read<UObject>(followAddress).getClass())
		{
			const std::string structName = Memory::read<UObject>(followAddress).getClass()->getCName();
			if (structName != "nil" && !structName.empty())
			{
				const auto info = EngineCore::getInfoOfObject(structName);
				if (!info || !info->valid)
				{
					Platform::formatTo(errorText, "Object not found in the packages!");
					Logger::log(LogLevel::Warning, "LIVE EDITOR", "Object not found in the packages!");
					goto failed;
				}
				tab.struc = static_cast<EngineStructs::Struct*>(info->target);

				tab.isClass = info->type == ObjectInfo::OI_Class;

				tab.origin = std::string(offsetsVec[selector].name) + "->";
				tab.found = true;
				memset(errorText, 0, sizeof(errorText));

				LiveMemory::addNewBlock(address, 8);
				tabs.push_back(tab);

				populateStrucGraph(tab.struc);
				performSearch();

				bRenderAddInspector = false;
				ImGui::EndDisabled();
				memset(errorText, 0, sizeof(errorText));
				memset(displayName, 0, sizeof(displayName));
				address = 0;
				followAddress = 0;
				checked = false;
				once = false;
				return;
			}
			Logger::log(LogLevel::Warning, "LIVE EDITOR", "Getting UObject type failed!");
			Platform::formatTo(errorText, "Getting UObject type failed!");
		}

	failed:
		checked = false;
	}
	ImGui::EndDisabled();
}

void windows::LiveEditor::renderAddInspector()
{
	if (!bRenderAddInspector)
		return;

	static ImVec2 smallWindow = ImVec2(500, 270);
	const ImVec2 bigWindow = Window::getSize();

	ImGui::SetCursorPos(ImVec2(bigWindow.x / 2 - smallWindow.x / 2, bigWindow.y / 2 - smallWindow.y / 2));

	ImGui::BeginChild("Add New Inspector", smallWindow, true, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove);
	Widgets::placeInCenter(merge(ICON_FA_MAGNIFYING_GLASS_PLUS, " Add New Inspector"));
	if (ImGui::BeginTabBar("TabBar"))
	{
		auto isAddingAddressFromSearchBox = addAddressAddressValue != "";
		if (ImGui::BeginTabItem("Add Address", &isAddingAddressFromSearchBox))
		{
			smallWindow = ImVec2(500, 270);
			renderAddAddress();
			ImGui::EndTabItem();
		}

		if (ImGui::BeginTabItem("Add Offset"))
		{
			smallWindow = ImVec2(500, 380);
			renderAddOffset();
			ImGui::EndTabItem();
		}

		ImGui::EndTabBar();
	}

	ImGui::EndChild();
}

std::string windows::LiveEditor::appendSecret(const std::string& secret, const std::string& newName, const int offset)
{
	return std::string(secret + "->" + std::to_string(offset) + newName);
}

void windows::LiveEditor::drawReadWriteableField(LiveMemory::MemoryBlock* block, const int offset, const int bitOffset, bool isBit, const fieldType& type, const std::string& secret)
{
	if (!block)
		return;

	const std::string varSecret = std::string("##" + secret + std::to_string(offset) + ":" + std::to_string(bitOffset)).c_str();

	ImGui::PushItemWidth(70);

	switch (type.propertyType)
	{
	case PropertyType::Int8Property:
	{
		auto val = block->read<int8_t>(offset);
		if (ImGui::DragScalar(varSecret.c_str(), ImGuiDataType_S8, &val))
		{
			block->write(offset, val);
			Memory::write(block->gameAddress + offset, val);
		}
		break;
	}

	case PropertyType::Int16Property:
	{
		auto val = block->read<int16_t>(offset);
		if (ImGui::DragScalar(varSecret.c_str(), ImGuiDataType_S16, &val))
		{
			block->write(offset, val);
			Memory::write(block->gameAddress + offset, val);
		}
		break;
	}

	case PropertyType::IntProperty:
	{
		auto val = block->read<int>(offset);
		if (ImGui::DragInt(varSecret.c_str(), &val))
		{
			block->write(offset, val);
			Memory::write(block->gameAddress + offset, val);
		}
		break;
	}

	case PropertyType::Int64Property:
	{
		auto val = block->read<int64_t>(offset);
		if (ImGui::DragScalar(varSecret.c_str(), ImGuiDataType_S64, &val))
		{
			block->write(offset, val);
			Memory::write(block->gameAddress + offset, val);
		}
		break;
	}

	case PropertyType::UInt16Property:
	{
		auto val = block->read<uint16_t>(offset);
		if (ImGui::DragScalar(varSecret.c_str(), ImGuiDataType_U16, &val))
		{
			block->write(offset, val);
			Memory::write(block->gameAddress + offset, val);
		}
		break;
	}

	case PropertyType::UInt32Property:
	{
		auto val = block->read<uint32_t>(offset);
		if (ImGui::DragScalar(varSecret.c_str(), ImGuiDataType_U32, &val))
		{
			block->write(offset, val);
			Memory::write(block->gameAddress + offset, val);
		}
		break;
	}

	case PropertyType::UInt64Property:
	{
		auto val = block->read<uint64_t>(offset);
		if (ImGui::DragScalar(varSecret.c_str(), ImGuiDataType_U64, &val))
		{
			block->write(offset, val);
			Memory::write(block->gameAddress + offset, val);
		}
		break;
	}

	case PropertyType::DoubleProperty:
	{
		auto val = block->read<double>(offset);
		if (ImGui::DragScalar(varSecret.c_str(), ImGuiDataType_Double, &val))
		{
			block->write(offset, val);
			Memory::write(block->gameAddress + offset, val);
		}
		break;
	}
	case PropertyType::FloatProperty:
	{
		auto val = block->read<float>(offset);
		if (ImGui::DragScalar(varSecret.c_str(), ImGuiDataType_Float, &val))
		{
			block->write(offset, val);
			Memory::write(block->gameAddress + offset, val);
		}
		break;
	}
	case PropertyType::ByteProperty:
	case PropertyType::BoolProperty:
	{
		if (type.name == TYPE_CHAR)
		{
			auto val = block->read<int8_t>(offset);
			if (ImGui::DragScalar(varSecret.c_str(), ImGuiDataType_S8, &val))
			{
				block->write(offset, val);
				Memory::write(block->gameAddress + offset, val);
			}
			break;
		}
		if (type.name == TYPE_UCHAR)
		{
			auto val = block->read<uint8_t>(offset);
			if (ImGui::DragScalar(varSecret.c_str(), ImGuiDataType_U8, &val))
			{
				block->write(offset, val);
				Memory::write(block->gameAddress + offset, val);
			}
			break;
		}

		bool value;
		if (isBit)
		{
			value = (block->read<char>(offset) >> bitOffset & 1) == 1;
		}
		else
		{
			value = block->read<bool>(offset);
		}
		if (ImGui::Checkbox(std::string("##" + secret + std::to_string(offset) + ":" + std::to_string(bitOffset)).c_str(), &value))
		{
			char c = Memory::read<char>(block->gameAddress + offset);
			if (value)
				c |= (1 << bitOffset);
			else
				c &= ~(1 << bitOffset);
			Memory::write(block->gameAddress + offset, c);
			block->write(offset, c);
		}
		break;
	}

	default:
		ImGui::PopItemWidth();

		ImGui::Dummy({ 0, 0 });
		return;
	}
	ImGui::PopItemWidth();
}

void windows::LiveEditor::drawMemberArrayProperty(const EngineStructs::Member& member, LiveMemory::MemoryBlock* block, const std::string& secret, int innerOffset, uint64_t parentAddr, int depth)
{
	if (!block)
		return;

	ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);
	if (ImGui::TreeNode(std::string(member.type.name + "##" + secret + std::to_string(member.offset + innerOffset)).c_str()))
	{
		ImGui::PopStyleColor();

		if (member.type.subTypes.size() != 1)
		{
			ImGui::Text("Broken TArray!");
			ImGui::TreePop();
			return;
		}

		ImGui::SameLine();

		ImGui::TextColored(Theme::Colors::classGreen, member.type.subTypes[0].name.c_str());

		if (member.type.subTypes[0].propertyType == PropertyType::ObjectProperty || member.type.subTypes[0].propertyType == PropertyType::ClassProperty)
		{
			Widgets::sameLineEx(0);
			ImGui::Text("*");
		}
		ImGui::SameLine();

		ImGui::TextColored(Theme::Colors::varPink, member.name.c_str());

		const auto arr = block->read<TArray<uint64_t>>(member.offset + innerOffset);
		ImGui::SameLine();
		ImGui::TextColored(Theme::Colors::grayedOut, "(Count: %d) 0x%llX", arr.Count, arr.Data);

		if (arr.Data == nullptr || arr.Count <= 0)
		{
			ImGui::TreePop();
			return;
		}

		if (!member.type.subTypes[0].clickable && getSize(member.type.subTypes[0].name) > 0 && getSize(member.type.subTypes[0].name) != -1)
		{
			const auto subBlock = LiveMemory::addNewBlock(reinterpret_cast<uint64_t>(arr.Data), getSize(member.type.subTypes[0].name) * arr.Count);
			if (!subBlock)
			{
				ImGui::TreePop();
				return;
			}
			for (int i = 0; i < arr.Count; i++)
			{
				drawReadWriteableField(subBlock, getSize(member.type.subTypes[0].name) * i, 0, false, member.type.subTypes[0], appendSecret(secret, member.type.name + std::to_string(reinterpret_cast<uint64_t>(arr.Data)), i));
			}
			ImGui::TreePop();
			return;
		}

		EngineStructs::Struct* st;
		if (!isValidStructName(reinterpret_cast<uint64_t>(arr.Data), member.type.subTypes[0].name, st))
		{
			ImGui::TextColored(Theme::Colors::red, "Struct or Class doesnt exist in the SDK!");
			ImGui::TreePop();
			return;
		}

		if (member.type.subTypes[0].propertyType == PropertyType::ObjectProperty || member.type.subTypes[0].propertyType == PropertyType::ClassProperty)
		{
			const auto arrBlock = LiveMemory::addNewBlock(reinterpret_cast<uint64_t>(arr.Data), 8 * arr.Count);
			if (!arrBlock)
			{
				ImGui::TextColored(Theme::Colors::red, "Could not load memory block for the array!");
				ImGui::TreePop();
				return;
			}

			const uint64_t firstIndexPtr = arrBlock->read<uint64_t>(0);

			if (!isValidStructName(firstIndexPtr, member.type.subTypes[0].name, st, true))
			{
				ImGui::TextColored(Theme::Colors::red, "Struct or Class doesnt exist in the SDK!");
				ImGui::TreePop();
				return;
			}

			std::vector<uint64_t> objs(arr.Count);

			if (arrBlock->buffer)
				memcpy(objs.data(), reinterpret_cast<void*>(arrBlock->buffer), arr.Count * 8);

			for (int i = 0; i < objs.size(); i++)
			{
				const auto& objPtr = objs[i];
				ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);

				char addressBuf[30] = { 0 };
				Platform::formatTo(addressBuf, "0x%llX", objPtr);

				if (ImGui::TreeNode(std::string(std::to_string(i) + " " + member.type.subTypes[0].name + "##" + secret + std::to_string(objPtr)).c_str()))
				{
					ImGui::PopStyleColor();
					Widgets::sameLineEx(0);

					ImGui::Text("*");
					ImGui::SameLine();

					ImGui::TextColored(Theme::Colors::varBlue, std::string(addressBuf).c_str());

					LiveMemory::addNewBlock(objPtr, st->size);

					renderStruct(st, objPtr, member.name, appendSecret(secret, member.type.name + std::to_string(objPtr), member.offset + innerOffset), "", depth + 1);
					ImGui::TreePop();
					continue;
				}
				ImGui::PopStyleColor();
				Widgets::sameLineEx(0);
				ImGui::Text("*");
				ImGui::SameLine();

				if (!arrBlock->valid())
					Widgets::spinner();
				else
					ImGui::TextColored(Theme::Colors::varBlue, std::string(addressBuf).c_str());
			}
		}
		else
		{
			const auto subBlock = LiveMemory::addNewBlock(reinterpret_cast<uint64_t>(arr.Data), st->size * arr.Count);
			if (!subBlock)
			{
				ImGui::TextColored(Theme::Colors::red, "Could not load memory block for the array!");
				ImGui::TreePop();
				return;
			}

			for (int i = 0; i < arr.Count; i++)
				drawStructProperty(st, member.name + "_" + std::to_string(i), subBlock,
				                   appendSecret(secret, member.type.name + std::to_string(reinterpret_cast<uint64_t>(arr.Data)), i), st->size * i + innerOffset, depth + 1);
		}
		ImGui::TreePop();
		return;
	}

	ImGui::PopStyleColor();

	if (member.type.subTypes.size() > 0)
	{
		ImGui::SameLine();
		ImGui::TextColored(Theme::Colors::classGreen, member.type.subTypes[0].name.c_str());
		if (member.type.subTypes[0].propertyType == PropertyType::ObjectProperty || member.type.subTypes[0].propertyType == PropertyType::ClassProperty)
		{
			Widgets::sameLineEx(0);
			ImGui::Text("*");
		}
	}
	ImGui::SameLine();
	ImGui::TextColored(Theme::Colors::varPink, member.name.c_str());
	ImGui::SameLine();

	if (!block->valid())
		Widgets::spinner();
	else
	{
		const auto arr = block->read<TArray<uint64_t>>(member.offset);
		ImGui::TextColored(Theme::Colors::grayedOut, "(Count: %d) 0x%llX", arr.Count, arr.Data);
	}
}

void windows::LiveEditor::drawStructProperty(const EngineStructs::Struct* struc, const std::string& name, LiveMemory::MemoryBlock* block, const std::string& secret, int offset, int depth)
{
	if (!block)
		return;
	const auto& subStruct = struc;

	if (struc->cppName == "FVector" || struc->cppName == "FRotator")
	{
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 10);
		ImGui::TextColored(Theme::Colors::classGreen, struc->cppName.c_str());
		ImGui::SameLine();
		ImGui::TextColored(Theme::Colors::varPink, name.c_str());
		ImGui::SameLine();
		ImGui::TextColored(Theme::Colors::grayedOut, "(");
		Widgets::sameLineEx(0);
		for (const auto& subMember : struc->definedMembers)
		{
			drawNonclickableMember(subMember, block, offset, secret, true);
			Widgets::sameLineEx(10, -3);
		}
		ImGui::TextColored(Theme::Colors::grayedOut, ")");
		return;
	}

	if (struc->cppName == "FLinearColor")
	{
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 10);
		ImGui::TextColored(Theme::Colors::classGreen, struc->cppName.c_str());
		ImGui::SameLine();
		ImGui::TextColored(Theme::Colors::varPink, name.c_str());

		ImVec4 color = ImVec4(block->read<float>(offset), block->read<float>(offset + 4), block->read<float>(offset + 8), block->read<float>(offset + 0xC));

		ImGui::PushItemWidth(400);
		ImGui::SameLine();
		if (ImGui::ColorEdit4(std::string("##" + struc->cppName + secret + std::to_string(offset)).c_str(), &color.x))
		{
			block->write(offset, color);
			Memory::write(block->gameAddress + offset, color);
		}
		ImGui::PopItemWidth();
		return;
	}
	ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);

	if (ImGui::TreeNode(std::string(struc->cppName + "##" + secret + std::to_string(offset)).c_str()))
	{
		ImGui::PopStyleColor();
		ImGui::SameLine();
		ImGui::TextColored(Theme::Colors::varPink, name.c_str());

		if (subStruct->inherited)
		{
			for (int i = subStruct->supers.size(); i > 0; i--)
			{
				auto& super = subStruct->supers[i - 1];

				EngineStructs::Struct* superStruct;

				if (isValidStructName(block->gameAddress, super->cppName, superStruct))
				{
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);

					if (ImGui::TreeNodeEx(std::string(superStruct->cppName + "##" + secret + std::to_string(offset)).c_str(), ImGuiTreeNodeFlags_NoTreePushOnOpen))
					{
						ImGui::PopStyleColor();
						drawMembers(superStruct, block->gameAddress, secret, offset, depth);
					}
					else
						ImGui::PopStyleColor();
				}
			}
		}

		else
		{
			drawMembers(subStruct, block->gameAddress, secret, offset, depth);
		}
		ImGui::TreePop();
	}
	else
	{
		ImGui::PopStyleColor();
		ImGui::SameLine();
		ImGui::TextColored(Theme::Colors::varPink, name.c_str());
	}
}

void windows::LiveEditor::drawNonclickableMember(const EngineStructs::Member& member, LiveMemory::MemoryBlock* block, int innerOffset, const std::string& secret, bool simple)
{
	if (!block)
		return;

	const int combinedOffset = member.offset + innerOffset;

	if (simple)
		ImGui::TextColored(Theme::Colors::varPink, "%s:", member.name.c_str());
	else
	{
		ImGui::TextColored(Theme::Colors::varTypeBlue, member.type.name.c_str());
		ImGui::SameLine();
		ImGui::TextColored(Theme::Colors::varPink, member.name.c_str());
	}

	Widgets::sameLineEx(8, -3);

	if (!block->valid())
		Widgets::spinner();
	else
		drawReadWriteableField(block, combinedOffset, member.bitOffset, member.isBit, member.type, secret);
}

void windows::LiveEditor::drawMemberObjectProperty(const EngineStructs::Member& member, LiveMemory::MemoryBlock* block, const std::string& secret, int innerOffset, uint64_t parentAddr, int depth)
{
	const auto memberPtr = block->read<uint64_t>(member.offset + innerOffset);
	ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);
	if (ImGui::TreeNode(std::string(member.type.name + "##" + secret + std::to_string(member.offset + innerOffset)).c_str()))
	{
		ImGui::PopStyleColor();

		Widgets::sameLineEx(0);
		ImGui::Text("*");

		ImGui::SameLine();
		ImGui::TextColored(Theme::Colors::varPink, member.name.c_str());

		ImGui::SameLine();
		ImGui::TextColored(Theme::colToVec(255, 255, 255, 150), "0x%llX", memberPtr);

		EngineStructs::Struct* newStruct;

		if (memberPtr != 0 && isValidStructName(memberPtr, member.type.name, newStruct, true))
		{
			if (!LiveMemory::addNewBlock(memberPtr, newStruct->size))
			{
				Logger::log(LogLevel::Warning, "LIVEEDITOR", "Could not add new memory block for 0x%llX (%s) with size %d!", static_cast<unsigned long long>(memberPtr), member.name.c_str(), newStruct->size);
			}

			else
				renderStruct(newStruct, memberPtr, member.name, appendSecret(secret, member.type.name, member.offset + innerOffset), "", depth + 1);
		}

		ImGui::TreePop();
		return;
	}

	ImGui::PopStyleColor();

	Widgets::sameLineEx(0);
	ImGui::Text("*");
	ImGui::SameLine();
	ImGui::TextColored(Theme::Colors::varPink, member.name.c_str());
	ImGui::SameLine();
	if (!block->valid())
		Widgets::spinner();
	else
		ImGui::TextColored(Theme::colToVec(255, 255, 255, 150), "0x%llX", memberPtr);
}

void windows::LiveEditor::drawTEnumAsByteProperty(const EngineStructs::Member& member, const EngineStructs::Enum* subEnum, LiveMemory::MemoryBlock* block,
                                                  const std::string& secret, int innerOffset)
{
	std::vector<std::string> items;

	std::ranges::transform(subEnum->members, std::back_inserter(items),
	                       [](const std::pair<std::string, int>& pair)
	                       {
		                       return pair.first;
	                       });

	ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 10);

	ImGui::TextColored(Theme::Colors::classGreen, member.type.name.c_str());
	ImGui::SameLine();

	ImGui::TextColored(Theme::Colors::varPink, member.name.c_str());

	int value = block->read<uint8_t>(member.offset + innerOffset);
	for (int i = 0; i < subEnum->members.size(); ++i)
	{
		if (subEnum->members[i].second == value)
		{
			value = i;
			break;
		}
	}

	Widgets::sameLineEx(10, -3);
	ImGui::PushItemWidth(350);
	if (ImGui::BeginCombo(std::string("##" + secret + member.name).c_str(), value >= 0 ? items[value].c_str() : ""))
	{
		for (int i = 0; i < items.size() - 1; ++i)
		{
			const bool isSelected = (value == i);
			if (ImGui::Selectable(items[i].c_str(), isSelected))
			{
				value = i;

				Logger::log(LogLevel::Debug, "LIVEEDITOR", "selected new index %d (%s : %d)", value, subEnum->members[value].first.c_str(), subEnum->members[value].second);
				uint8_t newData = subEnum->members[value].second;
				block->write(member.offset + innerOffset, newData);
				Memory::write(block->gameAddress + member.offset + innerOffset, newData);
			}
			if (isSelected)
			{
				ImGui::SetItemDefaultFocus();
			}
		}
		ImGui::EndCombo();
	}
	ImGui::PopItemWidth();
}

void windows::LiveEditor::drawMembers(const EngineStructs::Struct* struc, uint64_t address, const std::string& secret, int innerOffset, int depth)
{
	if (depth >= MAX_RECURSION_DEPTH_SAFEGUARD)
	{
		ImGui::TextColored(Theme::Colors::red, "Max recursion depth reached");
		return;
	}

	const auto block = LiveMemory::getMemoryBlock(address);

	if (!block)
	{
		ImGui::TextColored(Theme::Colors::red, "Invalid memory block??");
		return;
	}

	for (const auto& member : struc->definedMembers)
	{
		if (member.missed)
			continue;

		const auto posX = ImGui::GetCursorPosX();

		if (member.isBit)
			ImGui::TextColored(Theme::Colors::red, "+%04X:%d", member.offset + innerOffset, member.bitOffset);
		else
			ImGui::TextColored(Theme::Colors::red, "+%04X", member.offset + innerOffset);

		ImGui::SameLine();

		ImGui::SetCursorPosX(posX + 75);

		if (member.type.clickable)
		{
			switch (member.type.propertyType)
			{
			case PropertyType::ObjectProperty:
			case PropertyType::ClassProperty:
				drawMemberObjectProperty(member, block, secret, innerOffset, struc->memoryAddress, depth + 1);
				break;

			case PropertyType::ArrayProperty:
				drawMemberArrayProperty(member, block, secret, innerOffset, struc->memoryAddress, depth + 1);
				break;

			case PropertyType::StructProperty:
			{
				EngineStructs::Struct* subStruct;

				if (isValidStructName(address, member.type.name, subStruct))
				{
					drawStructProperty(subStruct, member.name, block, secret, innerOffset + member.offset, depth + 1);
				}
				break;
			}

			case PropertyType::NameProperty:

				ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 10);
				ImGui::TextColored(Theme::Colors::classGreen, member.type.name.c_str());
				ImGui::SameLine();
				ImGui::TextColored(Theme::Colors::varPink, member.name.c_str());
				ImGui::SameLine();

				ImGui::TextColored(Theme::Colors::stringRed, EngineCore::FNameToString(block->read<FName>(member.offset + innerOffset)).c_str());
				break;

			case PropertyType::ByteProperty:
			{
				EngineStructs::Enum* subEnum;

				if (member.type.subTypes.size() == 1 && isValidEnumName(member.type.subTypes[0].name, subEnum))
				{
					drawTEnumAsByteProperty(member, subEnum, block, secret, innerOffset);
				}
				break;
			}
			default:

				ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 10);
				ImGui::TextColored(Theme::Colors::classGreen, member.type.name.c_str());
				ImGui::SameLine();
				ImGui::TextColored(Theme::Colors::varPink, member.name.c_str());

				if (!block->valid())
				{
					ImGui::SameLine();
					Widgets::spinner();
				}
				break;
			}
			continue;
		}

		ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 10);
		drawNonclickableMember(member, block, innerOffset, secret);
	}
}

void windows::LiveEditor::renderStruct(const EngineStructs::Struct* struc, uint64_t address, const std::string& name, const std::string& secret, const std::string& origin, int depth)
{
	if (ImGui::Button(std::string(std::string(ICON_FA_CLIPBOARD) + "##" + std::to_string(address) + secret).c_str()))
	{
		char addressBuf[30];
		Platform::formatTo(addressBuf, "0x%llX", address);
		Widgets::copyToClipboard(std::string(addressBuf));
		Logger::log(LogLevel::Info, "PACKAGEVIEWER", "Copied address to clipboard!");
	}

	ImGui::SameLine();
	if (origin.length() > 0)
		ImGui::TextColored(Theme::Colors::red, origin.c_str());
	else
		ImGui::TextColored(Theme::Colors::red, "0x%llX", address);

	ImGui::SameLine();

	if (ImGui::Button(std::string(std::string(ICON_FA_CLIPBOARD) + "##" + struc->cppName + secret).c_str()))
	{
		Widgets::copyToClipboard(struc->cppName);
		Logger::log(LogLevel::Debug, "PACKAGEVIEWER", "Copied struct name to clipboard!");
	}
	ImGui::SameLine();

	ImGui::TextColored(Theme::Colors::classGreen, struc->cppName.c_str());
	ImGui::SameLine();
	ImGui::TextColored(Theme::Colors::varBlue, name.c_str());

	for (int i = struc->supers.size(); i > 0; i--)
	{
		auto& super = struc->supers[i - 1];

		EngineStructs::Struct* superStruct;

		if (isValidStructName(address, super->cppName, superStruct))
		{
			ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);

			if (ImGui::TreeNodeEx(std::string(superStruct->cppName + "##" + appendSecret(secret, superStruct->cppName, struc->getInheritedSize())).c_str(), ImGuiTreeNodeFlags_NoTreePushOnOpen))
			{
				ImGui::PopStyleColor();

				drawMembers(superStruct, address, secret, 0, depth);

				ImGui::Separator();
			}
			else
				ImGui::PopStyleColor();
		}

		else
			ImGui::TextColored(Theme::Colors::red, "Struct not found!");
	}

	if (struc->supers.size() > 0)
	{
		ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);

		if (ImGui::TreeNodeEx(std::string(struc->cppName + "##" + appendSecret(secret, struc->cppName, struc->getInheritedSize())).c_str(), ImGuiTreeNodeFlags_NoTreePushOnOpen))
		{
			ImGui::PopStyleColor();

			drawMembers(struc, address, secret, 0, depth);
		}
		else
			ImGui::PopStyleColor();
	}
	else
	{
		drawMembers(struc, address, secret);
	}

	ImGui::Separator();
}

bool windows::LiveEditor::isValidStructName(uint64_t classPointer, const std::string& CName, EngineStructs::Struct*& outStruct, bool lookForBest)
{
	if (classPointer != 0 && guessSuperClass && lookForBest)
	{
		std::string superName = "";
		bool found = false;

		if (realSuperClassCache.contains(classPointer))
		{
			superName = realSuperClassCache[classPointer];
			found = true;
		}
		else
		{
			const auto obj = ObjectsManager::getUObject<UObject>(classPointer);
			if (obj->getClass())
				superName = obj->getClass()->getCName();
		}
		if (superName == "nil" || superName.empty())
			goto tryAgain;

		const auto info = EngineCore::getInfoOfObject(superName);
		if (!info || !info->valid || !(info->type == ObjectInfo::OI_Class || info->type == ObjectInfo::OI_Struct))
			goto tryAgain;

		outStruct = static_cast<EngineStructs::Struct*>(info->target);

		if (!found)
			realSuperClassCache.insert(std::pair(classPointer, superName));
		return true;
	}
tryAgain:

	const auto info = EngineCore::getInfoOfObject(CName);
	if (!info || !info->valid)
		return false;

	outStruct = static_cast<EngineStructs::Struct*>(info->target);

	return true;
}

bool windows::LiveEditor::isValidEnumName(const std::string& CName, EngineStructs::Enum*& enu)
{
	const auto info = EngineCore::getInfoOfObject(CName);
	if (!info || !info->valid || info->type != ObjectInfo::OI_Enum)
		return false;

	enu = static_cast<EngineStructs::Enum*>(info->target);

	return true;
}

windows::LiveEditor::LiveEditor()
{
}

bool windows::LiveEditor::renderLaunchPopup()
{
	static bool accepted = false;
	if (accepted)
	{
		liveEditorStarted = true;
		return true;
	}
	ImGui::PushStyleVar(ImGuiStyleVar_WindowTitleAlign, ImVec2(0.5f, 0.5f));

	const ImVec2 bigWindow = Window::getSize();

	ImGui::SetNextWindowFocus();

	ImGui::Begin(merge(ICON_FA_QUESTION, " Live Editor - Warning"), nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove);
	ImGui::SetWindowSize(ImVec2(400, 200), ImGuiCond_Once);
	const ImVec2 smallWindow = ImGui::GetWindowSize();
	ImGui::SetWindowPos(ImVec2(bigWindow.x / 2 - smallWindow.x / 2, bigWindow.y / 2 - smallWindow.y / 2));
	ImGui::PopStyleVar();

	ImGui::TextWrapped("You are about to launch the live editor. Make sure you saved all your changes before starting "
	                   "the the live editor, because crashes can happen very easily. This is still a beta feature!");
	ImGui::Dummy(ImVec2(60, 0));
	ImGui::SameLine();
	if (ImGui::Button("Cancel", ImVec2(120, 30)))
	{
		ImGui::End();
		return true;
	}

	ImGui::SameLine();
	if (ImGui::Button("Continue", ImVec2(120, 30)))
	{
		LiveMemory::cacheBlocks();
		liveEditorStarted = true;
		accepted = true;
		ImGui::End();
		return true;
	}

	ImGui::End();
	return false;
}

bool windows::LiveEditor::renderQuitPopup()
{
	static bool accepted = false;
	if (accepted)
	{
		liveEditorStarted = false;
		return true;
	}
	ImGui::PushStyleVar(ImGuiStyleVar_WindowTitleAlign, ImVec2(0.5f, 0.5f));

	const ImVec2 bigWindow = Window::getSize();

	ImGui::SetNextWindowFocus();

	ImGui::Begin(merge(ICON_FA_QUESTION, " Live Editor - Warning"), nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove);
	ImGui::SetWindowSize(ImVec2(400, 200), ImGuiCond_Once);
	const ImVec2 smallWindow = ImGui::GetWindowSize();
	ImGui::SetWindowPos(ImVec2(bigWindow.x / 2 - smallWindow.x / 2, bigWindow.y / 2 - smallWindow.y / 2));
	ImGui::PopStyleVar();

	ImGui::TextWrapped("You are about to quit the live editor. All your progress is saved and all structs automatically update "
	                   "if you make any changes in the editor.");
	ImGui::Dummy(ImVec2(60, 0));
	ImGui::SameLine();
	if (ImGui::Button("Cancel", ImVec2(120, 30)))
	{
		ImGui::End();
		return true;
	}

	ImGui::SameLine();
	if (ImGui::Button("Continue", ImVec2(120, 30)))
	{
		liveEditorStarted = false;
		accepted = true;
		ImGui::End();
		return true;
	}

	ImGui::End();
	return false;
}

void windows::LiveEditor::renderLiveEditor()
{
	ImGui::BeginChild("LiveTabChild", ImVec2(330, ImGui::GetWindowSize().y - LogWindow::getLogWindowYSize() - 40), true, ImGuiWindowFlags_NoScrollbar);
	if (ImGui::Button("Add Inspector"))
		bRenderAddInspector = true;
	if (tabs.size() > 0)
		if (ImGui::Button("Search for class/member"))
			bRenderSearchBox = true;

	if (ImGui::BeginListBox("##liveInspectorList", ImVec2(ImGui::GetWindowSize().x - 15, ImGui::GetWindowSize().y - 50)))
	{
		for (int i = 0; i < tabs.size(); i++)
		{
			const bool is_selected = (tabPicked == i);
			if (ImGui::Selectable(tabs[i].name.c_str(), is_selected))
			{
				tabPicked = i;
				bRenderSearchResults = false;

				StrucGraph::getInstance()->clear();
				populateStrucGraph(tabs[i].struc);
				performSearch();

				Logger::log(LogLevel::Info, "LIVE", "opened tab %d", tabPicked);
			}
		}
		ImGui::EndListBox();
	}
	ImGui::EndChild();

	ImGui::SameLine();

	ImGui::BeginChild("LiveViewerChild", ImVec2(ImGui::GetWindowSize().x - 350, ImGui::GetWindowSize().y - LogWindow::getLogWindowYSize() - 40), true, ImGuiWindowFlags_NoScrollbar);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, { 0, 0 });

	auto renderTab = [&](EditorTab tab)
	{
		if (tab.type == TabTypeAddress)
		{
			renderStruct(tab.struc, tab.address, tab.name, tab.name + std::to_string(tab.address));
		}

		else if (tab.type == TabTypeOffset && LiveMemory::getMemoryBlock(tab.address))
		{
			const auto block = LiveMemory::getMemoryBlock(tab.address);

			const uint64_t address = block->read<uint64_t>(0);

			if (address != 0)
			{
				LiveMemory::addNewBlock(address, tab.struc->size);

				char addressBuf[30] = { 0 };
				Platform::formatTo(addressBuf, "0x%llX", address);

				renderStruct(tab.struc, address, tab.name, tab.name + std::to_string(tab.address), tab.origin + std::string(addressBuf), 0);
			}

			else
			{
				ImGui::TextColored(Theme::Colors::classOrange, "Wait");
				ImGui::SameLine();
				Widgets::spinner();
			}
		}
	};

	ImGui::BeginChild("LiveViewerChildInspector", ImVec2(ImGui::GetWindowSize().x, ImGui::GetWindowSize().y), true, ImGuiWindowFlags_HorizontalScrollbar);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, { 0, 0 });

	if (tabs.size() > 0 && tabPicked < tabs.size() && !bRenderAddInspector && !bRenderSearchBox)
	{
		const auto& tab = tabs[tabPicked];

		renderTab(tab);
	}
	else
	{
		ImGui::TextColored(Theme::Colors::classOrange, "Please select an item from the inspector on the left, or add something to inspect");
	}

	ImGui::PopStyleVar();
	ImGui::EndChild();

	ImGui::PopStyleVar();
	ImGui::EndChild();

	renderAddInspector();
	renderSearchBox();
}

bool windows::LiveEditor::LiveEditorStarted()
{
	return liveEditorStarted;
}

void windows::LiveEditor::renderEditPopUp()
{
	if (!liveEditorStarted)
		return;

	ImGui::Spacing();
	ImGui::Checkbox("Get Object by Class", &guessSuperClass);
	ImGui::SameLine();
	ImGui::Text(ICON_FA_QUESTION);
	if (ImGui::IsItemHovered())
	{
		ImGui::BeginTooltip();
		ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
		ImGui::TextUnformatted("Normally when opening a node (e.g AActor* actor), it will display the AActor class and its inherited classes. "
		                       "Though most of the time the UObject actually has even more classes than defined from the Engine. By enabling this, the "
		                       "Engine will search the UObject->ClassPrivate->SuperStruct.Name to get the real class and inherited classes. Careful, this "
		                       "might give wong results! If no SuperStruct exists, it will use the Engine definition.");
		ImGui::PopTextWrapPos();
		ImGui::EndTooltip();
	}
	if (guessSuperClass)
	{
		if (ImGui::Button("Clear superclass cache"))
		{
			Logger::log(LogLevel::Info, "LIVE", "Cleared superclass cache!");
			realSuperClassCache.clear();
		}
		ImGui::SameLine();
		ImGui::Text(ICON_FA_QUESTION);
		if (ImGui::IsItemHovered())
		{
			ImGui::BeginTooltip();
			ImGui::PushTextWrapPos(ImGui::GetFontSize() * 35.0f);
			ImGui::TextUnformatted("In case you enabled the \"Guess Object by class\" you can clear the cache that holds information of UObjects "
			                       "real classes in case you get wrong results.");
			ImGui::PopTextWrapPos();
			ImGui::EndTooltip();
		}
	}
}

void windows::LiveEditor::topmostCallback()
{
}

void windows::LiveEditor::renderSearchBox()
{
	if (!bRenderSearchBox) return;

	static ImVec2 smallWindow = ImVec2(860, 730);
	static ImVec2 closeButtonPos = ImVec2(10, 10);
	const ImVec2 bigWindow = Window::getSize();

	ImGui::SetCursorPos(ImVec2(bigWindow.x / 2 - smallWindow.x / 2, (bigWindow.y / 2 - smallWindow.y / 2) - 100));

	ImGui::BeginChild("Search for classes/members", smallWindow, true, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoMove);
	Widgets::placeInCenter(merge(ICON_FA_MAGNIFYING_GLASS_PLUS, " Search for classes/members"));

	auto trim = [](char* str)
	{
		while (std::isspace(*str))
		{
			str++;
		}

		char* end = str + std::strlen(str) - 1;
		while (end > str && std::isspace(*end))
		{
			*end-- = '\0';
		}
	};

	auto renderResult = [&](const NodeAndMember& node, const EngineStructs::Member& member, bool isLastEntry)
	{
		auto isPointer = false;
		auto typeColor = Theme::Colors::classGreen;
		auto typeInfo = member.type;
		std::string subType = "";
		if (member.type.subTypes.size() > 0)
		{
			typeInfo = member.type.subTypes[0];
			subType = "<" + member.type.subTypes[0].name + ">";
		}
		isPointer = typeInfo.propertyType == PropertyType::ObjectProperty || member.type.propertyType == PropertyType::ClassProperty;
		if (typeInfo.propertyType == PropertyType::BoolProperty) typeColor = Theme::Colors::varTypeBlue;
		if (typeInfo.propertyType == PropertyType::EnumProperty) typeColor = Theme::Colors::varTypeBlue;

		char addressBuf[30];
		Platform::formatTo(addressBuf, "0x%llX", node.first->memoryAddress + member.offset);

		ImGui::Text(isLastEntry ? ICON_FA_ANGLES_RIGHT : ICON_FA_CARET_DOWN);
		ImGui::SameLine();
		ImGui::TextColored(typeColor, (member.type.name + subType + (isPointer ? "* " : " ")).c_str());
		ImGui::SameLine();
		ImGui::TextColored(Theme::Colors::varPink, node.second.c_str());
		if (isPointer)
		{
			ImGui::SameLine();
			if (ImGui::Button(merge(ICON_FA_MAGNIFYING_GLASS_PLUS, ("##" + std::to_string(node.first->memoryAddress) + ":" + std::to_string(member.offset)).c_str())))
			{
				bRenderAddInspector = true;
				bRenderSearchBox = false;
				memcpy(addAddressNameValue, node.second.c_str(), sizeof(addAddressNameValue));
				Platform::formatTo(addAddressAddressValue, "%s", addressBuf);
			}
		}
	};

	trim(searchText);

	ImGui::InputTextWithHint("##liveInspectorSearchInput", "Search for classes and members", searchText, sizeof(searchText));
	ImGui::SameLine();
	if (ImGui::Button(ICON_FA_MAGNIFYING_GLASS))
		previousSearchText = "";
	performSearch();

	ImGui::BeginChild("LiveViewerSubView", ImVec2(0, ImGui::GetWindowSize().y - 120), true, ImGuiWindowFlags_NoScrollbar);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, { 0, 0 });

	if (bFindingPaths)
	{
		ImGui::TextColored(Theme::Colors::classOrange, "Searching...");
		ImGui::SameLine();
		Widgets::spinner();
	}
	else if (bDisplayPaths)
	{
		if (discoveredPaths.size() > 0)
		{
			std::sort(discoveredPaths.begin(), discoveredPaths.end(), [](std::vector<NodeAndMember> a, std::vector<NodeAndMember> b)
			          { return a.size() < b.size(); });

			int pathNum = 0;
			auto prefix = std::string("Path ");
			auto root = tabs[tabPicked].struc;
			for (auto& path : discoveredPaths)
			{
				pathNum++;
				if (pathNum == 1) ImGui::SetNextItemOpen(true, ImGuiCond_Always);

				auto nextMemberName = path.size() > 1 ? path[1].second : "<target>";
				auto text = " via " + path[0].second + "->" + nextMemberName + +" (levels: " + std::to_string(path.size()) + ")";
				if (ImGui::TreeNode(("##Path" + std::to_string(pathNum)).c_str()))
				{
					ImGui::SameLine();
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::green);
					ImGui::Button((prefix + std::to_string(pathNum)).c_str());
					ImGui::PopStyleColor();
					ImGui::SameLine();
					ImGui::TextColored(Theme::Colors::white, text.c_str());

					int subPathIndex = 0;
					for (auto& node : path)
					{
						for (auto& member : node.first->definedMembers)
						{
							if (member.name == node.second)
							{
								renderResult(node, member, ++subPathIndex >= path.size());
								break;
							}
						}
					}

					ImGui::TreePop();
				}
				else
				{
					ImGui::SameLine();
					ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::green);
					ImGui::Button((prefix + std::to_string(pathNum)).c_str());
					ImGui::PopStyleColor();
					ImGui::SameLine();
					ImGui::TextColored(Theme::Colors::white, text.c_str());
				}
			}
		}
		else
		{
			Logger::log(LogLevel::Error, "LIVE", "Failed to find any paths... this is a bug!");
		}
	}
	else
	{
		renderSearchResults();
	}

	ImGui::PopStyleVar();

	ImGui::EndChild();

	ImGui::SetCursorPosX(smallWindow.x / 2 - 25);
	if (ImGui::Button("Close", ImVec2(50, 30)))
		bRenderSearchBox = false;

	ImGui::EndChild();
}

void windows::LiveEditor::renderSearchResults()
{
	auto searchTextString = convertToLowercase(std::string(searchText));
	performSearch(searchTextString);

	auto findPaths = [&]()
	{
		bFindingPaths = true;
		std::thread([]
		            {
			auto& searchResult = searchResults[searchResultPicked];
			const auto& root = tabs[tabPicked].struc;

			discoveredPaths = StrucGraph::getInstance()->findAllPaths(root, NodeAndMember(searchResult, searchResultMember));

			if (searchResultMember.empty())
			{
				for (auto& path : discoveredPaths)
					path.pop_back();
			}

			bFindingPaths = false;
			bDisplayPaths = true; })
		    .detach();
	};

	if (ImGui::BeginListBox("##liveInspectorSearchResults", ImVec2(ImGui::GetWindowSize().x - 15, ImGui::GetWindowSize().y - 15)))
	{
		for (int i = 0; i < searchResults.size(); i++)
		{
			ImGui::TextColored(Theme::Colors::red, "+%04X", searchResults[i]->memoryAddress);
			ImGui::SameLine();

			const bool is_selected = (searchResultPicked == i);
			ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::classGreen);
			if (ImGui::TreeNodeEx(
			        std::string(searchResults[i]->cppName + "##" + std::to_string(searchResults[i]->memoryAddress)).c_str(),
			        ImGuiTreeNodeFlags_DefaultOpen))
			{
				if (ImGui::Selectable(((searchResults[i]->isClass ? "Class " : "Struct ") + searchResults[i]->cppName).c_str(), is_selected))
				{
					searchResultPicked = i;
					searchResultMember = "";
					bRenderSearchResults = false;
					findPaths();
				}

				ImGui::PushStyleColor(ImGuiCol_Text, Theme::Colors::varPink);
				for (auto& member : searchResults[i]->definedMembers)
				{
					if (convertToLowercase(member.name).find(searchTextString) != std::string::npos)
					{
						if (member.isBit)
							ImGui::TextColored(Theme::Colors::red, "+%04X:%d", member.offset, member.bitOffset);
						else
							ImGui::TextColored(Theme::Colors::red, "+%04X  ", member.offset);
						ImGui::SameLine();

						if (ImGui::Selectable(member.name.c_str(), is_selected))
						{
							searchResultPicked = i;
							searchResultMember = member.name;
							bRenderSearchResults = false;
							findPaths();
						}
					}
				}
				ImGui::PopStyleColor();

				ImGui::TreePop();
			}
			ImGui::PopStyleColor();
		}
		ImGui::EndListBox();
	}
}

void windows::LiveEditor::performSearch()
{
	performSearch(convertToLowercase(searchText));
}

void windows::LiveEditor::performSearch(const std::string& searchString)
{
	const auto lowercasedSearchString = convertToLowercase(searchString);

	if (lowercasedSearchString == previousSearchText) return;
	previousSearchText = lowercasedSearchString;

	bDisplayPaths = false;

	const auto strucGraph = StrucGraph::getInstance();

	searchResults.clear();
	if (lowercasedSearchString == "")
	{
		for (const auto& node : *(strucGraph->nodes()))
		{
			searchResults.push_back(node);
		}
		return;
	}

	for (const auto& node : *(strucGraph->nodes()))
	{
		if (convertToLowercase(node->cppName).find(lowercasedSearchString) != std::string::npos)
		{
			searchResults.push_back(node);
			continue;
		}
		for (auto& member : node->definedMembers)
		{
			if (convertToLowercase(member.name).find(lowercasedSearchString) != std::string::npos)
			{
				searchResults.push_back(node);
				break;
			}
		}
	}
}

void windows::LiveEditor::populateStrucGraph(EngineStructs::Struct* struc)
{
	populateStrucGraph(struc, nullptr);
}

void windows::LiveEditor::populateStrucGraph(EngineStructs::Struct* struc, EngineStructs::Struct* strucParent)
{
	auto graph = StrucGraph::getInstance();
	std::deque<std::tuple<EngineStructs::Struct*, EngineStructs::Struct*, std::string>> queue{ { struc, strucParent, "" } };
	std::unordered_set<EngineStructs::Struct*> visited;

	bool dfs = true;
	std::tuple<EngineStructs::Struct*, EngineStructs::Struct*, std::string> stackEntry;

	while (queue.size() > 0)
	{
		if (dfs)
		{
			stackEntry = queue[queue.size() - 1];
			queue.pop_back();
		}
		else
		{
			stackEntry = queue[0];
			queue.pop_front();
		}

		const auto [node, parent, memberName] = stackEntry;

		if (visited.contains(node))
		{
			graph->addEdge({ parent, memberName }, node);
			continue;
		}
		visited.insert(node);

		if (parent != nullptr)
		{
			graph->addEdge({ parent, memberName }, node);
#ifdef _DEBUG
			printf("Add edge: %s::%s -> %s\n", parent->cppName.c_str(), memberName.c_str(), node->cppName.c_str());
			assert(graph->containsEdge({ parent, memberName }, node));
#endif
		}

		if (node->supers.size() > 0)
		{
			queue.push_back(std::tuple(node->supers[0], node, std::to_string(reinterpret_cast<uint64_t>(&node->supers[0]))));
		}

		for (auto& member : node->definedMembers)
		{
			if (member.type.clickable)
			{
				const auto address = node->memoryAddress + member.offset;

				switch (member.type.propertyType)
				{
				case PropertyType::ObjectProperty:
				case PropertyType::ClassProperty:
				case PropertyType::StructProperty:
					EngineStructs::Struct* childStruc;
					if (isValidStructName(address, member.type.name, childStruc))
					{
						queue.push_back(std::tuple(childStruc, node, member.name));
					}
					break;
				case PropertyType::ArrayProperty:
					switch (member.type.subTypes[0].propertyType)
					{
					case PropertyType::ObjectProperty:
					case PropertyType::ClassProperty:
					case PropertyType::StructProperty:
					{
						const auto block = LiveMemory::getMemoryBlock(node->memoryAddress);
						if (!block) break;
						if (member.type.subTypes.size() != 1) break;

						const auto arr = block->read<TArray<uint64_t>>(address);
						EngineStructs::Struct* childStruc;

						if (isValidStructName(reinterpret_cast<uint64_t>(arr.Data), member.type.subTypes[0].name, childStruc))
						{
							queue.push_back(std::tuple(childStruc, node, member.name));
						}
						break;
					}
					default:;
					}
					break;
				default:;
				}
				continue;
			}
		}
	}
}

std::string windows::LiveEditor::convertToLowercase(const std::string& str)
{
	std::string result = "";
	for (char ch : str) result += tolower(ch);

	return result;
}
