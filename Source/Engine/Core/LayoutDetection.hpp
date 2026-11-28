#pragma once

#include <string>

namespace LayoutDetection
{
	bool run();

	void onEngineOptionsChanged(bool versionChanged);

	const std::string& getLastSummary();
}
