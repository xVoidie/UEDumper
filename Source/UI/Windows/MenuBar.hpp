#pragma once

#include "Common/Common.hpp"

#include <array>

#include <imgui.h>

namespace windows
{
	class MenuBar
	{
		static inline bool bRenderHelpWindow = false;

		static inline std::unordered_map<std::string, std::array<char, 256>> patternInputs{};

		static void renderHelpWindow();

		static bool drawEngineOptions();

		static void drawLayoutOptions(bool& saveNeeded);

		static void drawOffsetOptions(bool engineLocked, bool& saveNeeded);

	public:
		MenuBar();

		static void render();

		static void drawEngineSettings(ImVec2 window, bool* show);
	};
}
