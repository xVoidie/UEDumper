#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Processes
{
	struct RunningProcess
	{
		uint32_t processId = 0;
		std::string name;
		int threadCount = 0;
		std::string mainThreadName;
	};

	std::vector<RunningProcess> list();
}
