#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace Driver
{
	struct ProcessInfo
	{
		int processId = 0;
		uint64_t baseAddress = 0;
	};

	struct RunningProcess
	{
		int processId = 0;
		std::string name;
		int threadCount = 0;
		std::string mainThreadName;
	};

	void init();

	ProcessInfo attach(const std::string& processName);

	ProcessInfo attach(int processId);

	std::vector<RunningProcess> listProcesses();

	void read(uint64_t address, void* buffer, uint64_t size);

	void write(uint64_t address, const void* buffer, uint64_t size);
}
