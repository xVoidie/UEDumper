#include "UI/Widgets.hpp"

#include <imgui_internal.h>

#include <cstdlib>

void Widgets::sameLineEx(const float spacingX, const float spacingY, const bool useNewY)
{
	ImGuiWindow* window = ImGui::GetCurrentWindow();
	if (window->SkipItems)
		return;

	window->DC.CursorPos.x = window->DC.CursorPosPrevLine.x + spacingX;
	window->DC.CursorPos.y = (useNewY ? window->DC.CursorPos.y : window->DC.CursorPosPrevLine.y) + spacingY;
	window->DC.CurrLineSize = window->DC.PrevLineSize;
	window->DC.CurrLineTextBaseOffset = window->DC.PrevLineTextBaseOffset;
	window->DC.IsSameLine = true;
}

bool Widgets::moveButton(const char* id, const ImVec2 buttonSize, float* newCalculatedPos)
{
	ImGuiWindow* window = ImGui::GetCurrentWindow();
	if (window->SkipItems)
		return false;

	const ImGuiStyle& style = ImGui::GetStyle();
	const ImGuiID itemId = window->GetID(id);

	const ImVec2 position(window->DC.CursorPos.x, window->DC.CursorPos.y + 5);
	const ImRect bounds(position, buttonSize + window->DC.CursorPos);

	ImGui::ItemSize(bounds, style.FramePadding.y);
	if (!ImGui::ItemAdd(bounds, itemId))
		return false;

	window->DrawList->AddRectFilled(bounds.Min, bounds.Max, ImGui::GetColorU32(ImGuiCol_Button), 4);
	window->DrawList->AddText({ bounds.Min.x + buttonSize.x / 2 - ImGui::CalcTextSize("-").x / 2, bounds.Min.y }, ImGui::GetColorU32(ImGuiCol_Text), "-");

	bool hovered = false;
	bool held = false;
	ImGui::ButtonBehavior(bounds, itemId, &hovered, &held, ImGuiButtonFlags_None);

	if (hovered)
		ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeNS);

	if (held && newCalculatedPos)
		*newCalculatedPos += ImGui::GetIO().MouseDelta.y;

	return held;
}

void Widgets::spinner(float radius, const float thickness, const int segmentCount, const ImVec2 position, const bool isRealWidget)
{
	ImGuiWindow* window = ImGui::GetCurrentWindow();
	if (window->SkipItems)
		return;

	const ImGuiStyle& style = ImGui::GetStyle();
	const auto time = static_cast<float>(ImGui::GetTime());
	constexpr float speed = 12.0f;

	if (radius <= 0.0f)
		radius = ImGui::GetFontSize();

	radius = radius / 2 - thickness * 0.75f;

	const ImVec2 origin = position.x == 0 && position.y == 0 ? ImVec2(window->DC.CursorPos.x + 5, window->DC.CursorPos.y) : position;
	const ImVec2 size(radius * 2, (radius + style.FramePadding.y) * 2);
	const ImRect bounds(origin, ImVec2(origin.x + size.x, origin.y + size.y));

	if (isRealWidget)
	{
		ImGui::ItemSize(bounds, style.FramePadding.y);
		if (!ImGui::ItemAdd(bounds, 0))
			return;
	}

	window->DrawList->PathClear();

	const int start = static_cast<int>(ImSin(time * 1.8f) * static_cast<float>(segmentCount - 5));
	const float minimumAngle = IM_PI * 2.0f * static_cast<float>(std::abs(start)) / static_cast<float>(segmentCount);
	const float maximumAngle = IM_PI * 2.0f * static_cast<float>(segmentCount - 3) / static_cast<float>(segmentCount);
	const ImVec2 centre(origin.x + radius, origin.y + radius + style.FramePadding.y);

	for (int segment = 0; segment < segmentCount; segment++)
	{
		const float angle = minimumAngle + static_cast<float>(segment) / static_cast<float>(segmentCount) * (maximumAngle - minimumAngle);
		window->DrawList->PathLineTo(ImVec2(centre.x + ImCos(angle + time * speed) * radius, centre.y + ImSin(angle + time * speed) * radius));
	}

	window->DrawList->PathStroke(ImGui::ColorConvertFloat4ToU32(ImVec4(0.28f, 0.56f, 1.00f, 1.00f)), 0, thickness);
}

bool Widgets::doubleArrowButton(const char* id, const ImGuiDir direction)
{
	const float size = ImGui::GetFrameHeight();
	const ImVec2 position = ImGui::GetCursorScreenPos();

	const bool pressed = ImGui::InvisibleButton(id, ImVec2(size, size));
	const ImGuiCol background = ImGui::IsItemActive() ? ImGuiCol_ButtonActive : ImGui::IsItemHovered() ? ImGuiCol_ButtonHovered
	                                                                                                   : ImGuiCol_Button;

	ImDrawList* drawList = ImGui::GetWindowDrawList();
	drawList->AddRectFilled(position, ImVec2(position.x + size, position.y + size), ImGui::GetColorU32(background), ImGui::GetStyle().FrameRounding);

	const float arrowWidth = size * 0.25f;
	const ImU32 textColor = ImGui::GetColorU32(ImGuiCol_Text);

	for (const float offset : { -arrowWidth * 0.55f, arrowWidth * 0.55f })
	{
		const float centerX = position.x + size / 2 + offset;
		const float centerY = position.y + size / 2;
		const float tipX = direction == ImGuiDir_Left ? centerX - arrowWidth / 2 : centerX + arrowWidth / 2;
		const float baseX = direction == ImGuiDir_Left ? centerX + arrowWidth / 2 : centerX - arrowWidth / 2;

		drawList->AddTriangleFilled(ImVec2(tipX, centerY), ImVec2(baseX, centerY - arrowWidth), ImVec2(baseX, centerY + arrowWidth), textColor);
	}

	return pressed;
}

void Widgets::placeInCenter(const std::string& text, const float offset)
{
	const float x = ImGui::GetWindowSize().x / 2 - ImGui::CalcTextSize(text.c_str()).x / 2;

	ImGui::SetCursorPosX(x - offset);
	ImGui::TextUnformatted(text.c_str());
}

void Widgets::copyToClipboard(const std::string& text)
{
	ImGui::SetClipboardText(text.c_str());
}
