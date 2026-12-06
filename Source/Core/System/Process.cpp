#include "Core/System/Process.hpp"

#include "Core/Base/Platform.hpp"

#include <algorithm>
#include <utility>

namespace
{
	constexpr uint16_t dosSignature = 0x5A4D;
	constexpr uint32_t elfSignature = 0x464C457F;
	constexpr uint64_t peHeaderOffsetField = 0x3C;
	constexpr uint64_t peSizeOfImageField = 0x50;
	constexpr uint64_t elfProgramHeaderOffsetField = 0x20;
	constexpr uint64_t elfProgramHeaderSizeField = 0x36;
	constexpr uint64_t elfProgramHeaderCountField = 0x38;
	constexpr uint64_t elfSegmentAddressField = 0x10;
	constexpr uint64_t elfSegmentMemorySizeField = 0x28;
	constexpr uint32_t elfLoadableSegment = 1;
}

const char* Process::Describe(const AttachError error)
{
	switch (error)
	{
	case AttachError::NotFound: return "The process isn't running.";
	case AttachError::AccessDenied:
#if UEDUMPER_WINDOWS
		return "Access denied. Run UEDumper as administrator.";
#else
		return "Access denied. Run UEDumper as root, grant it CAP_SYS_PTRACE (setcap cap_sys_ptrace=eip), or set "
		       "kernel.yama.ptrace_scope to 0.";
#endif
	case AttachError::NoMainModule: return "Couldn't find the game's main module.";
	}

	return "Couldn't attach to the process.";
}

Process::Process(Process&& other) noexcept : processId(std::exchange(other.processId, 0)), processName(std::move(other.processName)),
                                             mainImage(std::move(other.mainImage)), handle(std::exchange(other.handle, -1))
{
}

Process& Process::operator=(Process&& other) noexcept
{
	if (this == &other)
		return *this;

	Close();

	processId = std::exchange(other.processId, 0);
	processName = std::move(other.processName);
	mainImage = std::move(other.mainImage);
	handle = std::exchange(other.handle, -1);

	return *this;
}

Process::~Process()
{
	Close();
}

bool Process::IsInsideMainModule(const uint64_t address) const
{
	return address >= mainImage.baseAddress && address < mainImage.baseAddress + mainImage.size;
}

uint64_t Process::ReadImageSize(const uint64_t imageBase) const
{
	const auto signature = Read<uint32_t>(imageBase);

	if ((signature & 0xFFFF) == dosSignature)
	{
		const auto peHeaderOffset = Read<uint32_t>(imageBase + peHeaderOffsetField);

		return Read<uint32_t>(imageBase + peHeaderOffset + peSizeOfImageField);
	}

	if (signature != elfSignature)
		return 0;

	const auto programHeaderOffset = Read<uint64_t>(imageBase + elfProgramHeaderOffsetField);
	const auto programHeaderSize = Read<uint16_t>(imageBase + elfProgramHeaderSizeField);
	const auto programHeaderCount = Read<uint16_t>(imageBase + elfProgramHeaderCountField);

	uint64_t lowestAddress = UINT64_MAX;
	uint64_t highestAddress = 0;

	for (uint16_t index = 0; index < programHeaderCount; index++)
	{
		const uint64_t programHeader = imageBase + programHeaderOffset + static_cast<uint64_t>(index) * programHeaderSize;

		if (Read<uint32_t>(programHeader) != elfLoadableSegment)
			continue;

		const auto segmentAddress = Read<uint64_t>(programHeader + elfSegmentAddressField);
		const auto segmentMemorySize = Read<uint64_t>(programHeader + elfSegmentMemorySizeField);

		lowestAddress = std::min(lowestAddress, segmentAddress);
		highestAddress = std::max(highestAddress, segmentAddress + segmentMemorySize);
	}

	return highestAddress > lowestAddress ? highestAddress - lowestAddress : 0;
}
