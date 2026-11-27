#pragma once

#include "Common/Common.hpp"

#include <imgui.h>

namespace windows
{
	class MenuBar
	{
		static inline bool bRenderHelpWindow = false;

		static void renderHelpWindow();

	public:
		MenuBar();

		static void render();

		static void drawEngineSettings(ImVec2 window, bool* show);
	};
}
