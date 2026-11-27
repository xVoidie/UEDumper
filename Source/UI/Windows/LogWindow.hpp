#pragma once

#include "Common/Common.hpp"

namespace windows
{
	class LogWindow
	{
		static inline int oldSize = 0;

		static inline float logWindowYSize = 250;

	public:
		LogWindow();

		static void render();

		static void renderEditPopup();

		static float getLogWindowYSize();

		static void topmostCallback();
	};
}
