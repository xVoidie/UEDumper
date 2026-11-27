#pragma once

#include "Common/Common.hpp"
#include "Engine/Core/EngineStructs.hpp"

namespace windows
{
	class DumpProgress
	{
		static inline bool bAlreadyCompleted = false;
		static inline bool bIsBusy = false;

		struct dumpProgress
		{
			int64_t finishedBytes = 0;
			int64_t totalBytes = 1;
			CopyStatus status = CopyStatus::CS_idle;
		};

	public:
		DumpProgress();

		static bool render();

		static bool isBusy();

		static bool isAlreadyCompleted();
	};
}
