#pragma once

#include <imgui.h>

#include <string>

namespace Widgets
{
	void sameLineEx(float spacingX, float spacingY = 0.0f, bool useNewY = false);

	bool moveButton(const char* id, ImVec2 buttonSize, float* newCalculatedPos);

	void spinner(float radius = 0.0f, float thickness = 5.0f, int segmentCount = 20, ImVec2 position = ImVec2(0, 0), bool isRealWidget = true);

	bool doubleArrowButton(const char* id, ImGuiDir direction);

	void placeInCenter(const std::string& text, float offset = 0.0f);

	void copyToClipboard(const std::string& text);
}
