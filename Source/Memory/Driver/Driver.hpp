#pragma once

#include <cstdint>
#include <string>

namespace Driver
{
	struct ProcessInfo
	{
		int processId = 0;
		uint64_t baseAddress = 0;
	};

	void init();

	ProcessInfo attach(const std::string& processName);

	ProcessInfo attach(int processId);

	void read(uint64_t address, void* buffer, uint64_t size);

	void write(uint64_t address, const void* buffer, uint64_t size);
}
