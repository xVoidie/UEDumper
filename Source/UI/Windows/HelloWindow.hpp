#pragma once

#include "Common/Common.hpp"

namespace windows
{
	class HelloWindow
	{
		static inline bool alreadyCompleted = false;

	public:
		HelloWindow();

		static bool render();

		static bool isCompleted();

		static void setCompleted();

		static void renderProjectPopup();
	};
}
