#pragma once

#include "Common/Common.hpp"

namespace windows
{
	class PackageWindow
	{
		static inline bool alreadyCompleted = false;

		static inline bool showUndefinedStructs = false;

		static inline int anyProgressDone = 0;
		static inline int anyProgressTotal = 1;

		static inline bool presentTopMostCallback = false;

		static void renderUndefinedStructs();

		static void copyPackageNames();

	public:
		PackageWindow();

		static bool render();

		static void renderEditPopup();

		static void renderProjectPopup();

		static void topmostCallback();
	};
}
