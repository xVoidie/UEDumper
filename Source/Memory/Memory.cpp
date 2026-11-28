#include "Memory/Memory.hpp"

#include "Memory/Driver/Driver.hpp"
#include "Common/Logger.hpp"
#include "Config/Offsets.hpp"

namespace
{
	struct DosHeader
	{
		uint16_t magic;
		uint8_t unused[58];
		int32_t newHeaderOffset;
	};

	struct PeFileHeader
	{
		uint16_t machine;
		uint16_t numberOfSections;
		uint32_t timeDateStamp;
		uint32_t pointerToSymbolTable;
		uint32_t numberOfSymbols;
		uint16_t sizeOfOptionalHeader;
		uint16_t characteristics;
	};

	struct PeSectionHeader
	{
		char name[8];
		uint32_t virtualSize;
		uint32_t virtualAddress;
		uint32_t sizeOfRawData;
		uint32_t pointerToRawData;
		uint32_t pointerToRelocations;
		uint32_t pointerToLinenumbers;
		uint16_t numberOfRelocations;
		uint16_t numberOfLinenumbers;
		uint32_t characteristics;
	};

	struct ElfHeader
	{
		uint8_t identification[16];
		uint16_t type;
		uint16_t machine;
		uint32_t version;
		uint64_t entry;
		uint64_t programHeaderOffset;
		uint64_t sectionHeaderOffset;
		uint32_t flags;
		uint16_t headerSize;
		uint16_t programHeaderEntrySize;
		uint16_t programHeaderCount;
		uint16_t sectionHeaderEntrySize;
		uint16_t sectionHeaderCount;
		uint16_t sectionNameIndex;
	};

	struct ElfProgramHeader
	{
		uint32_t type;
		uint32_t flags;
		uint64_t offset;
		uint64_t virtualAddress;
		uint64_t physicalAddress;
		uint64_t fileSize;
		uint64_t memorySize;
		uint64_t alignment;
	};

	static_assert(sizeof(DosHeader) == 64);
	static_assert(sizeof(PeFileHeader) == 20);
	static_assert(sizeof(PeSectionHeader) == 40);
	static_assert(sizeof(ElfHeader) == 64);
	static_assert(sizeof(ElfProgramHeader) == 56);

	constexpr uint16_t DOS_SIGNATURE = 0x5A4D;
	constexpr uint32_t NT_SIGNATURE = 0x00004550;
	constexpr uint32_t ELF_LOADABLE_SEGMENT = 1;
	constexpr uint32_t ELF_EXECUTABLE_FLAG = 1;

	struct CodeRegion
	{
		uint64_t start = 0;
		std::vector<uint8_t> bytes;
	};

	std::vector<CodeRegion> readPeCodeRegions(const uint64_t imageBase)
	{
		const auto dosHeader = Memory::read<DosHeader>(imageBase);
		const uint64_t ntHeaderAddress = imageBase + dosHeader.newHeaderOffset;

		if (Memory::read<uint32_t>(ntHeaderAddress) != NT_SIGNATURE)
		{
			Logger::log(LogLevel::Error, "MEMORY", "PE image at 0x%llX has an invalid NT signature!", static_cast<unsigned long long>(imageBase));
			return {};
		}

		const auto fileHeader = Memory::read<PeFileHeader>(ntHeaderAddress + sizeof(uint32_t));
		const uint64_t sectionTable = ntHeaderAddress + sizeof(uint32_t) + sizeof(PeFileHeader) + fileHeader.sizeOfOptionalHeader;

		std::vector<PeSectionHeader> sections(fileHeader.numberOfSections);
		Memory::read(sectionTable, reinterpret_cast<uint64_t>(sections.data()), sections.size() * sizeof(PeSectionHeader));

		std::vector<CodeRegion> regions;

		for (const auto& section : sections)
		{
			if (std::string(section.name, strnlen(section.name, sizeof(section.name))) != ".text")
				continue;

			CodeRegion region{ imageBase + section.virtualAddress, std::vector<uint8_t>(section.virtualSize) };
			Memory::read(region.start, reinterpret_cast<uint64_t>(region.bytes.data()), region.bytes.size());

			regions.push_back(std::move(region));
		}

		return regions;
	}

	std::vector<CodeRegion> readElfCodeRegions(const uint64_t imageBase)
	{
		const auto header = Memory::read<ElfHeader>(imageBase);

		std::vector<ElfProgramHeader> programHeaders(header.programHeaderCount);
		Memory::read(imageBase + header.programHeaderOffset, reinterpret_cast<uint64_t>(programHeaders.data()), programHeaders.size() * sizeof(ElfProgramHeader));

		uint64_t firstLoadAddress = UINT64_MAX;

		for (const auto& programHeader : programHeaders)
		{
			if (programHeader.type == ELF_LOADABLE_SEGMENT)
				firstLoadAddress = std::min(firstLoadAddress, programHeader.virtualAddress & ~uint64_t{ 0xFFF });
		}

		std::vector<CodeRegion> regions;

		for (const auto& programHeader : programHeaders)
		{
			if (programHeader.type != ELF_LOADABLE_SEGMENT || !(programHeader.flags & ELF_EXECUTABLE_FLAG))
				continue;

			CodeRegion region{ imageBase + programHeader.virtualAddress - firstLoadAddress, std::vector<uint8_t>(programHeader.memorySize) };
			Memory::read(region.start, reinterpret_cast<uint64_t>(region.bytes.data()), region.bytes.size());

			regions.push_back(std::move(region));
		}

		return regions;
	}

	std::vector<CodeRegion> readCodeRegions(const uint64_t imageBase)
	{
		if (Memory::read<uint16_t>(imageBase) == DOS_SIGNATURE)
			return readPeCodeRegions(imageBase);

		if (Memory::read<uint32_t>(imageBase) == 0x464C457F)
			return readElfCodeRegions(imageBase);

		Logger::log(LogLevel::Error, "MEMORY", "Module at 0x%llX is neither a PE nor an ELF image!", static_cast<unsigned long long>(imageBase));
		return {};
	}

	bool matchesPattern(const uint8_t* bytes, const char* pattern, const std::string& mask)
	{
		for (size_t index = 0; index < mask.size(); index++)
		{
			if (mask[index] == 'x' && bytes[index] != static_cast<uint8_t>(pattern[index]))
				return false;
		}

		return true;
	}

	uint64_t readImageSize(const uint64_t imageBase)
	{
		const auto magic = Memory::read<uint32_t>(imageBase);

		if ((magic & 0xFFFF) == 0x5A4D)
		{
			const auto peHeaderOffset = Memory::read<uint32_t>(imageBase + 0x3C);

			return Memory::read<uint32_t>(imageBase + peHeaderOffset + 0x50);
		}

		if (magic != 0x464C457F)
			return 0;

		const auto programHeaderOffset = Memory::read<uint64_t>(imageBase + 0x20);
		const auto programHeaderSize = Memory::read<uint16_t>(imageBase + 0x36);
		const auto programHeaderCount = Memory::read<uint16_t>(imageBase + 0x38);

		constexpr uint32_t loadableSegment = 1;

		uint64_t lowestAddress = UINT64_MAX;
		uint64_t highestAddress = 0;

		for (uint16_t index = 0; index < programHeaderCount; index++)
		{
			const uint64_t programHeader = imageBase + programHeaderOffset + static_cast<uint64_t>(index) * programHeaderSize;

			if (Memory::read<uint32_t>(programHeader) != loadableSegment)
				continue;

			const auto virtualAddress = Memory::read<uint64_t>(programHeader + 0x10);
			const auto memorySize = Memory::read<uint64_t>(programHeader + 0x28);

			lowestAddress = std::min(lowestAddress, virtualAddress);
			highestAddress = std::max(highestAddress, virtualAddress + memorySize);
		}

		return highestAddress > lowestAddress ? highestAddress - lowestAddress : 0;
	}
}

Memory::Memory()
{
	Logger::log(LogLevel::Debug, "MEMORY", "Initializing memory class...");

	if (status == bad)
	{
		Driver::init();

		status = initialized;
		Logger::log(LogLevel::Info, "MEMORY", "Initialized Memory class!");
	}
}

static Memory::LoadError finishLoad(const Driver::ProcessInfo& process, uint64_t& baseAddress, int& processID)
{
	if (!process.processId)
	{
		Logger::log(LogLevel::Error, "MEMORY", "Error getting process ID!");
		return Memory::noProcessID;
	}

	if (!process.baseAddress)
	{
		Logger::log(LogLevel::Error, "MEMORY", "Error getting base address!");
		return Memory::noBaseAddress;
	}

	baseAddress = process.baseAddress;
	processID = process.processId;

	Logger::log(LogLevel::Info, "MEMORY", "Loaded Memory class!");
	return Memory::success;
}

Memory::LoadError Memory::load(const std::string& processName)
{
	if (status == bad)
	{
		Logger::log(LogLevel::Error, "MEMORY", "Memory::load called before the memory class was initialized!");
		return noProcessID;
	}

	if (status == loaded)
		return success;

	const LoadError result = finishLoad(Driver::attach(processName), baseAddress, processID);

	if (result == success)
	{
		status = loaded;
		imageSize = readImageSize(baseAddress);
	}

	return result;
}

Memory::LoadError Memory::load(const int processPID)
{
	if (status == bad)
	{
		Logger::log(LogLevel::Error, "MEMORY", "Memory::load called before the memory class was initialized!");
		return noProcessID;
	}

	if (status == loaded)
		return success;

	const LoadError result = finishLoad(Driver::attach(processPID), baseAddress, processID);

	if (result == success)
	{
		status = loaded;
		imageSize = readImageSize(baseAddress);
	}

	return result;
}

bool Memory::checkStatus()
{
	if (status == loaded)
		return true;

	static bool reported = false;

	if (!reported)
	{
		reported = true;
		Logger::log(LogLevel::Error, "MEMORY", "Memory was accessed before a process was loaded!");
	}

	return false;
}

Memory::MemoryStatus Memory::getStatus()
{
	return status;
}

uint64_t Memory::getBaseAddress()
{
	return baseAddress;
}

uint64_t Memory::getImageSize()
{
	return imageSize;
}

bool Memory::isPlausiblePointer(const uint64_t address)
{
	return address >= 0x10000 && address < 0x800000000000 && (address & 0x7) == 0;
}

bool Memory::isInsideImage(const uint64_t address)
{
	return imageSize && address >= baseAddress && address < baseAddress + imageSize;
}

bool Memory::isElfImage()
{
	return baseAddress != 0 && read<uint32_t>(baseAddress) == 0x464C457F;
}

int Memory::getProcessID()
{
	return processID;
}

std::vector<Driver::RunningProcess> Memory::getRunningProcesses()
{
	return Driver::listProcesses();
}

int Memory::getTotalReads()
{
	return totalReads;
}

int Memory::getTotalWrites()
{
	return totalWrites;
}

void Memory::read(const void* address, void* buffer, const uint64_t size)
{
	totalReads++;

	if (!checkStatus())
		return;

	Driver::read(reinterpret_cast<uint64_t>(address), buffer, size);
}

void Memory::write(void* address, const void* buffer, const uint64_t size)
{
	totalWrites++;

	if (!checkStatus())
		return;

	Driver::write(reinterpret_cast<uint64_t>(address), buffer, size);
}

uint64_t Memory::patternScan(const int flag, const char* pattern, const std::string& mask)
{
	static std::unordered_map<std::string, uint64_t> patternMap{};
	static std::vector<CodeRegion> codeRegions;
	static bool regionsLoaded = false;

	const auto patternKey = std::to_string(flag) + ':' + mask + ':' + std::string(pattern, mask.size());

	if (patternMap.contains(patternKey))
		return patternMap[patternKey];

	if (!regionsLoaded)
	{
		regionsLoaded = true;
		codeRegions = readCodeRegions(baseAddress);
	}

	for (const auto& region : codeRegions)
	{
		if (region.bytes.size() < mask.size())
			continue;

		const size_t lastStart = region.bytes.size() - mask.size();

		for (size_t index = 0; index <= lastStart; index++)
		{
			const uint8_t* candidate = region.bytes.data() + index;

			if (!matchesPattern(candidate, pattern, mask))
				continue;

			uint64_t result = region.start + index;

			if (flag & OFFSET_SIG_RVA)
			{
				int32_t relativeOffset = 0;
				std::memcpy(&relativeOffset, candidate + 3, sizeof(relativeOffset));

				result = region.start + index + relativeOffset + 7;
			}

			patternMap.insert(std::pair(patternKey, result));
			return result;
		}
	}

	return 0;
}
