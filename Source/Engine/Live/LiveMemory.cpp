#include "Engine/Live/LiveMemory.hpp"

#include "Common/Logger.hpp"
#include "Memory/Memory.hpp"

#include <cstring>

void LiveMemory::memoryLoop()
{
	Logger::log(LogLevel::Debug, "LIVEMEM", "Started block loop!");
	while (true)
	{
		{
			std::lock_guard lock(blocksMutex);

			const auto time = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
			auto i = memoryBlocks.begin();
			while (i != memoryBlocks.end())
			{
				if ((*i).second.usageCounter == 0)
				{
					++i;
					continue;
				}
				(*i).second.updateTimeStamp = time;
				Memory::read((*i).first, (*i).second.buffer, (*i).second.size);
				(*i).second.usageCounter = 0;
				++i;
			}
			for (auto& idx : memoryBlocks)
			{
				if (idx.second.usageCounter == 0)
					continue;

				idx.second.updateTimeStamp = time;
				Memory::read(idx.first, idx.second.buffer, idx.second.size);
				idx.second.usageCounter = 0;
			}
		}

		std::this_thread::sleep_for(std::chrono::milliseconds(MEMORY_UPDATE_SPEED));
	}
}

LiveMemory::LiveMemory()
{
}

LiveMemory::MemoryBlock* LiveMemory::addNewBlock(uint64_t address, int size)
{
	std::lock_guard lock(blocksMutex);

	if (memoryBlocks.contains(address))
	{
		auto& block = memoryBlocks[address];
		block.usageCounter++;

		if (size <= block.size)
			return &block;

		const auto grownBuffer = realloc(reinterpret_cast<void*>(block.buffer), size);
		if (!grownBuffer)
		{
			Logger::log(LogLevel::Error, "LIVEMEM", "Couldnt grow memory block to size %d", size);
			return &block;
		}

		std::memset(static_cast<char*>(grownBuffer) + block.size, 0, size - block.size);

		block.buffer = reinterpret_cast<uint64_t>(grownBuffer);
		block.size = size;

		return &block;
	}

	MemoryBlock b;
	b.gameAddress = address;
	b.buffer = reinterpret_cast<uint64_t>(calloc(1, size));
	if (!b.buffer)
	{
		Logger::log(LogLevel::Error, "LIVEMEM", "Couldnt add memory block with size %d", size);
		return nullptr;
	}
	b.usageCounter++;
	b.size = size;
	memoryBlocks.insert(std::pair(address, b));
	Logger::log(LogLevel::Info, "LIVEMEM", "Added block for 0x%p at 0x%p!", address, b.buffer);
	return &memoryBlocks[address];
}

void LiveMemory::freeBlock(uint64_t address)
{
	std::lock_guard lock(blocksMutex);

	if (!memoryBlocks.contains(address))
		return;

	free(reinterpret_cast<void*>(memoryBlocks[address].buffer));
	memoryBlocks.erase(address);

	Logger::log(LogLevel::Info, "LIVEMEM", "Deleted block for 0x%p!", address);
}

void LiveMemory::cacheBlocks()
{
	static bool done = false;
	if (done)
		return;

	done = true;
	std::thread(memoryLoop).detach();
}

LiveMemory::MemoryBlock* LiveMemory::getMemoryBlock(uint64_t address)
{
	std::lock_guard lock(blocksMutex);

	if (memoryBlocks.contains(address))
	{
		memoryBlocks[address].usageCounter++;
		return &memoryBlocks[address];
	}

	return nullptr;
}
