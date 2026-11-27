#pragma once

#include "Common/Common.hpp"

#define MEMORY_UPDATE_SPEED 500

class LiveMemory
{
public:
	struct MemoryBlock
	{
		uint64_t gameAddress = 0;
		uint64_t buffer = 0;
		int size = 0;
		int usageCounter = 0;
		std::time_t updateTimeStamp = 0;

		bool valid() const
		{
			return updateTimeStamp != 0;
		}

		template <typename T>
		T read(int offset)
		{
			T obj = T();
			if (offset + sizeof(T) > size)
			{
				return obj;
			}
			return *reinterpret_cast<T*>(buffer + offset);
		}

		template <typename T>
		void write(int offset, T& data)
		{
			T obj = T();
			if (offset + sizeof(T) > size)
			{
				return;
			}
			*reinterpret_cast<T*>(buffer + offset) = data;
		}
	};

private:
	static inline std::unordered_map<uint64_t, MemoryBlock> memoryBlocks{};

	static void memoryLoop();

public:
	LiveMemory();

	static MemoryBlock* addNewBlock(uint64_t address, int size);

	static void freeBlock(uint64_t address);

	static void cacheBlocks();

	static MemoryBlock* getMemoryBlock(uint64_t address);
};
