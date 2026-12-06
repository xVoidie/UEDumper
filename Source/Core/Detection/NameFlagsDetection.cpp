#include "Core/Detection/NameFlagsDetection.hpp"

#include "Core/Base/Logger.hpp"
#include "Core/Detection/ObjectArrayDetection.hpp"

#include <algorithm>
#include <array>
#include <cstring>

void NameFlagsDetection::DetectNameFlags(const Process& process, const std::vector<uint64_t>& objects, const int nameOffset, const EngineVersion version, EngineFeatures& features)
{
	const int sampleCount = static_cast<int>(objects.size());

	if (sampleCount < 50)
	{
		Logger::Log(LogLevel::Warning, "DETECTION", "Too few objects (%d) to detect the FName flags; keeping them", sampleCount);
		return;
	}

	int outerAfterEightBytes = 0;
	int outerAfterSixteenBytes = 0;
	int matchingSecondIndex = 0;
	int smallSecondValue = 0;

	for (const auto objectAddress : objects)
	{
		std::array<uint8_t, 0x18> nameBytes{};
		process.Read(objectAddress + nameOffset, nameBytes.data(), nameBytes.size());

		uint32_t firstIndex = 0;
		uint32_t secondValue = 0;
		uint64_t outerAfterEight = 0;
		uint64_t outerAfterSixteen = 0;

		std::memcpy(&firstIndex, nameBytes.data(), sizeof(firstIndex));
		std::memcpy(&secondValue, nameBytes.data() + 4, sizeof(secondValue));
		std::memcpy(&outerAfterEight, nameBytes.data() + 8, sizeof(outerAfterEight));
		std::memcpy(&outerAfterSixteen, nameBytes.data() + 16, sizeof(outerAfterSixteen));

		if (ObjectArrayDetection::HasImageVtable(process, outerAfterEight))
			outerAfterEightBytes++;

		if (ObjectArrayDetection::HasImageVtable(process, outerAfterSixteen))
			outerAfterSixteenBytes++;

		if (firstIndex == secondValue)
			matchingSecondIndex++;

		if (secondValue >= 1 && secondValue <= 4)
			smallSecondValue++;
	}

	if (std::max(outerAfterEightBytes, outerAfterSixteenBytes) < sampleCount / 2)
	{
		Logger::Log(LogLevel::Warning, "DETECTION", "Could not confirm the FName size from UObject::Outer (%d and %d of %d objects); keeping the FName flags",
		            outerAfterEightBytes, outerAfterSixteenBytes, sampleCount);
		return;
	}

	const bool supportsOutlineNumber = version >= EngineVersion::UE5_01;
	const bool hasTwelveByteName = outerAfterSixteenBytes > outerAfterEightBytes;
	const bool secondIsDisplayIndex = matchingSecondIndex * 2 > sampleCount;

	bool casePreserving = false;
	bool outlineNumber = false;

	if (hasTwelveByteName)
	{
		casePreserving = true;
	}
	else if (secondIsDisplayIndex && supportsOutlineNumber)
	{
		casePreserving = true;
		outlineNumber = true;
	}
	else
	{
		outlineNumber = supportsOutlineNumber && smallSecondValue < std::max(1, sampleCount * 3 / 100);
	}

	if (casePreserving != features.casePreservingName || outlineNumber != features.outlineNumber)
	{
		Logger::Log(LogLevel::Info, "DETECTION", "FName flags changed: case preserving name=%d, outline number=%d", casePreserving, outlineNumber);
	}

	features.casePreservingName = casePreserving;
	features.outlineNumber = outlineNumber;
}
