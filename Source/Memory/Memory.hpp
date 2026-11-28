#pragma once

#include "Common/Common.hpp"
#include "Memory/Driver/Driver.hpp"

class Memory
{
public:
	enum LoadError
	{
		noProcessID,
		noBaseAddress,
		success
	};

	enum MemoryStatus
	{
		bad,
		initialized,
		loaded
	};

protected:
	inline static uint64_t baseAddress = 0;
	inline static uint64_t imageSize = 0;
	inline static int processID = 0;

private:
	inline static MemoryStatus status = bad;

	inline static int totalReads = 0;

	inline static int totalWrites = 0;

public:
	Memory();

	static LoadError load(const std::string& processName);

	static LoadError load(int processPID);

	static bool checkStatus();

	static MemoryStatus getStatus();

	static uint64_t getBaseAddress();

	static uint64_t getImageSize();

	static bool isPlausiblePointer(uint64_t address);

	static bool isInsideImage(uint64_t address);

	static bool isElfImage();

	static int getProcessID();

	static std::vector<Driver::RunningProcess> getRunningProcesses();

	static int getTotalReads();

	static int getTotalWrites();

	static void read(const void* address, void* buffer, uint64_t size);

	static void read(uint64_t address, uint64_t buffer, uint64_t size)
	{
		read(reinterpret_cast<void*>(address), reinterpret_cast<void*>(buffer), size);
	}

	template <typename T>
	static T read(void* address)
	{
		T buffer{};
		std::memset(&buffer, 0, sizeof(T));
		read(address, &buffer, sizeof(T));

		return buffer;
	}

	template <typename T>
	static T read(uint64_t address)
	{
		return read<T>(reinterpret_cast<void*>(address));
	}

	static void write(void* address, const void* buffer, uint64_t size);

	template <typename T>
	static void write(void* address, T& data)
	{
		write(address, &data, sizeof(T));
	}

	template <typename T>
	static void write(uint64_t address, T& data)
	{
		write<T>(reinterpret_cast<void*>(address), data);
	}

	static uint64_t patternScan(int flag, const char* pattern, const std::string& mask);
};
