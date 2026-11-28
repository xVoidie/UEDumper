#include "Engine/Core/LayoutDetection.hpp"

#include "Common/Logger.hpp"
#include "Engine/Core/EngineCore.hpp"
#include "Engine/Core/ObjectsManager.hpp"
#include "Engine/Unreal/UnrealLayout.hpp"
#include "Memory/Memory.hpp"
#include "Settings/EngineSettings.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <vector>

namespace
{
	using NamePoolLayout = EngineSettings::NamePoolLayout;
	using ObjectArrayLayout = EngineSettings::ObjectArrayLayout;

	constexpr int itemSampleCount = 128;
	constexpr int objectSampleCount = 2048;
	constexpr size_t comparisonIndexSampleCount = 80;
	constexpr int maxObjectCount = 5000000;

	std::string lastSummary = "Load the game to detect the layouts.";

	bool isPlausiblePointer(const uint64_t address)
	{
		return address >= 0x10000 && address < 0x800000000000 && (address & 0x7) == 0;
	}

	bool isInsideImage(const uint64_t address)
	{
		const auto imageBase = Memory::getBaseAddress();
		const auto imageSize = Memory::getImageSize();

		return imageSize && address >= imageBase && address < imageBase + imageSize;
	}

	bool hasImageVtable(const uint64_t objectAddress)
	{
		if (!isPlausiblePointer(objectAddress))
			return false;

		const auto vtable = Memory::read<uint64_t>(objectAddress);

		return Memory::getImageSize() ? isInsideImage(vtable) : isPlausiblePointer(vtable);
	}

	std::optional<std::string> readPoolEntry(const uint64_t entryAddress, const NamePoolLayout& layout, const int maxLength)
	{
		const auto header = Memory::read<uint16_t>(entryAddress + layout.entryHeaderOffset);
		const bool isWide = (header & 1) != 0;
		const int length = header >> layout.lengthShift;

		if (length < 1 || length > maxLength)
			return std::nullopt;

		const uint64_t textAddress = entryAddress + layout.entryHeaderOffset + 2;

		std::string text(static_cast<size_t>(length), '\0');

		if (isWide)
		{
			std::vector<char16_t> wideText(static_cast<size_t>(length));
			Memory::read(reinterpret_cast<const void*>(textAddress), wideText.data(), wideText.size() * sizeof(char16_t));

			for (size_t index = 0; index < wideText.size(); index++)
			{
				if (wideText[index] < 0x20)
					return std::nullopt;

				text[index] = wideText[index] < 0x7F ? static_cast<char>(wideText[index]) : '?';
			}

			return text;
		}

		Memory::read(reinterpret_cast<const void*>(textAddress), text.data(), text.size());

		const bool isPrintable = std::ranges::all_of(text, [](const unsigned char character)
		                                             { return character >= 0x20 && character < 0x7F; });

		return isPrintable ? std::optional(text) : std::nullopt;
	}

	std::optional<std::string> resolvePoolName(const uint64_t gNames, const NamePoolLayout& layout, const uint32_t comparisonIndex)
	{
		const uint32_t blockIndex = comparisonIndex >> layout.blockBits;
		const uint32_t slotIndex = comparisonIndex & ((1u << layout.blockBits) - 1);

		if (blockIndex >= 0x2000)
			return std::nullopt;

		const auto block = Memory::read<uint64_t>(gNames + layout.blocksOffset + 8ull * blockIndex);
		if (!isPlausiblePointer(block))
			return std::nullopt;

		return readPoolEntry(block + static_cast<uint64_t>(slotIndex) * layout.entryStride, layout, 128);
	}

	std::vector<int> findValidatedStrides(const uint64_t firstBlock, const NamePoolLayout& layout)
	{
		std::vector<int> strides;

		for (const int stride : { 1, 2, 4 })
		{
			bool foundByteProperty = false;
			bool foundIntProperty = false;

			for (int slotIndex = 1; slotIndex <= 20; slotIndex++)
			{
				const auto name = readPoolEntry(firstBlock + static_cast<uint64_t>(slotIndex) * stride, layout, 128);
				if (!name)
					continue;

				foundByteProperty |= *name == "ByteProperty";
				foundIntProperty |= *name == "IntProperty";
			}

			if (foundByteProperty && foundIntProperty)
				strides.push_back(stride);
		}

		return strides;
	}

	int countEntryNames(const uint64_t firstBlock, const NamePoolLayout& layout, const int stride)
	{
		int count = 0;

		for (int slotIndex = 1; slotIndex <= 64; slotIndex++)
		{
			const auto name = readPoolEntry(firstBlock + static_cast<uint64_t>(slotIndex) * stride, layout, 128);

			if (name && name->size() >= 2)
				count++;
		}

		return count;
	}

	bool detectNamePool(const uint64_t gNames, NamePoolLayout& layout, std::vector<int>& validatedStrides)
	{
		for (const int blocksOffset : { 0x00, 0x40, 0x10, 0x08, 0x18, 0x20 })
		{
			const auto firstBlock = Memory::read<uint64_t>(gNames + blocksOffset);
			if (!isPlausiblePointer(firstBlock))
				continue;

			for (const int entryHeaderOffset : { 0, 4 })
			{
				for (const int lengthShift : { 6, 1 })
				{
					auto candidate = layout;
					candidate.blocksOffset = blocksOffset;
					candidate.entryHeaderOffset = entryHeaderOffset;
					candidate.lengthShift = lengthShift;

					const auto firstName = readPoolEntry(firstBlock, candidate, 8);
					if (!firstName || !firstName->starts_with("None"))
						continue;

					const auto strides = findValidatedStrides(firstBlock, candidate);
					if (strides.empty())
						continue;

					int bestScore = -1;

					for (const int stride : strides)
					{
						const int score = countEntryNames(firstBlock, candidate, stride);

						if (score > bestScore || (score == bestScore && stride == 2))
						{
							bestScore = score;
							candidate.entryStride = stride;
						}
					}

					layout = candidate;
					validatedStrides = strides;

					return true;
				}
			}
		}

		return false;
	}

	bool detectLegacyNames(const uint64_t gNames, NamePoolLayout& layout)
	{
		const auto firstChunk = Memory::read<uint64_t>(gNames + EngineSettings::_GNAMES_POOL_OFFSET);
		const auto firstEntry = isPlausiblePointer(firstChunk) ? Memory::read<uint64_t>(firstChunk) : 0;

		if (!isPlausiblePointer(firstEntry))
			return false;

		for (const int nameOffset : { 0x10, 0x0C })
		{
			std::array<char, 4> text{};
			Memory::read(reinterpret_cast<const void*>(firstEntry + nameOffset), text.data(), text.size());

			if (std::string_view(text.data(), text.size()) == "None")
			{
				layout.legacyNameOffset = nameOffset;
				return true;
			}
		}

		return false;
	}

	void refineNamePool(const uint64_t gNames, NamePoolLayout& layout, const std::vector<int>& validatedStrides, const std::vector<uint32_t>& comparisonIndices)
	{
		if (comparisonIndices.empty())
			return;

		const auto countResolved = [&](const NamePoolLayout& candidate)
		{
			return static_cast<int>(std::ranges::count_if(comparisonIndices, [&](const uint32_t comparisonIndex)
			                                              { return resolvePoolName(gNames, candidate, comparisonIndex).has_value(); }));
		};

		const int currentScore = countResolved(layout);

		auto bestLayout = layout;
		int bestScore = currentScore;
		auto bestKey = std::tuple(currentScore, true, layout.entryStride == 2, layout.blockBits == 16);

		for (int blockBits = 10; blockBits <= 20; blockBits++)
		{
			for (const int stride : validatedStrides)
			{
				if (blockBits == layout.blockBits && stride == layout.entryStride)
					continue;

				auto candidate = layout;
				candidate.blockBits = blockBits;
				candidate.entryStride = stride;

				const int score = countResolved(candidate);
				const auto key = std::tuple(score, false, stride == 2, blockBits == 16);

				if (key > bestKey)
				{
					bestKey = key;
					bestLayout = candidate;
					bestScore = score;
				}
			}
		}

		const int sampleCount = static_cast<int>(comparisonIndices.size());

		if (bestScore < std::max(8, sampleCount / 4))
		{
			Logger::log(LogLevel::Warning, "LAYOUT", "Name pool block evidence is too weak (%d/%d names resolved); keeping %d block bits and stride %d", bestScore, sampleCount,
			            layout.blockBits, layout.entryStride);
			return;
		}

		if (bestScore - currentScore < std::max(8, sampleCount / 10))
			return;

		layout = bestLayout;
	}

	bool detectChunkedHeader(const uint64_t gObjects, ObjectArrayLayout& layout)
	{
		std::array<uint8_t, 0x40> header{};
		Memory::read(reinterpret_cast<const void*>(gObjects), header.data(), header.size());

		const auto readInt = [&](const int offset)
		{
			int32_t value = 0;
			std::memcpy(&value, header.data() + offset, sizeof(value));

			return value;
		};

		constexpr std::array<std::pair<int, int>, 5> countOffsets{ {
			{ 0x08, 0x10 },
			{ 0x0C, 0x14 },
			{ 0x14, 0x1C },
			{ 0x14, 0x18 },
			{ 0x1C, 0x0C },
		} };

		for (const auto& [numElementsOffset, numChunksOffset] : countOffsets)
		{
			const int32_t numElements = readInt(numElementsOffset);
			const int32_t numChunks = readInt(numChunksOffset);

			if (numElements <= 0 || numElements > maxObjectCount || numChunks <= 0 || numChunks > 2048)
				continue;

			for (const int maxElementsOffset : { numElementsOffset - 4, numElementsOffset + 4 })
			{
				for (const int maxChunksOffset : { numChunksOffset - 4, numChunksOffset + 4 })
				{
					const int32_t maxElements = readInt(maxElementsOffset);
					const int32_t maxChunks = readInt(maxChunksOffset);

					if (maxChunks < numChunks || maxElements < numElements || maxElements % maxChunks != 0)
						continue;

					const int32_t elementsPerChunk = maxElements / maxChunks;
					const bool isChunkSize = elementsPerChunk >= 0x400 && elementsPerChunk <= 0x100000 && elementsPerChunk % 0x400 == 0;

					if (!isChunkSize || static_cast<int64_t>(numChunks) * elementsPerChunk < numElements)
						continue;

					layout.chunked = true;
					layout.objectsOffset = 0;
					layout.numElementsOffset = numElementsOffset;
					layout.maxElementsOffset = maxElementsOffset;
					layout.numChunksOffset = numChunksOffset;
					layout.maxChunksOffset = maxChunksOffset;
					layout.elementsPerChunk = elementsPerChunk;

					return true;
				}
			}
		}

		return false;
	}

	bool detectFlatHeader(const uint64_t gObjects, ObjectArrayLayout& layout)
	{
		const auto items = Memory::read<uint64_t>(gObjects);
		const auto maxElements = Memory::read<int32_t>(gObjects + 0x8);
		const auto numElements = Memory::read<int32_t>(gObjects + 0xC);

		if (!isPlausiblePointer(items) || numElements <= 0 || maxElements > maxObjectCount || numElements > maxElements)
			return false;

		layout.chunked = false;
		layout.objectsOffset = 0;
		layout.maxElementsOffset = 0x8;
		layout.numElementsOffset = 0xC;

		return true;
	}

	bool detectItemLayout(const uint64_t firstItems, ObjectArrayLayout& layout)
	{
		constexpr int largestStride = 32;

		std::vector<uint8_t> items(static_cast<size_t>(itemSampleCount) * largestStride);
		Memory::read(reinterpret_cast<const void*>(firstItems), items.data(), items.size());

		const auto pointerAt = [&](const size_t byteOffset)
		{
			uint64_t value = 0;
			std::memcpy(&value, items.data() + byteOffset, sizeof(value));

			return value;
		};

		struct Candidate
		{
			int vtableHits = 0;
			int validRun = 0;
			int stride = 0;
			int objectOffset = 0;
		};

		std::optional<Candidate> best;

		for (const int stride : { 16, 24, 32 })
		{
			for (const int objectOffset : { 0, 8, 16 })
			{
				if (objectOffset + 8 > stride)
					continue;

				Candidate candidate{ 0, 0, stride, objectOffset };

				for (int index = 0; index < itemSampleCount; index++)
				{
					const auto objectAddress = pointerAt(static_cast<size_t>(index) * stride + objectOffset);
					const bool isObjectSlot = objectAddress == 0 || (isPlausiblePointer(objectAddress) && !isInsideImage(objectAddress));

					if (!isObjectSlot)
						break;

					candidate.validRun++;

					if (hasImageVtable(objectAddress))
						candidate.vtableHits++;
				}

				if (!best || std::tie(candidate.vtableHits, candidate.validRun) > std::tie(best->vtableHits, best->validRun))
					best = candidate;
			}
		}

		auto packedLayout = layout;
		packedLayout.itemStride = largestStride;
		packedLayout.packedItems = true;

		int packedHits = 0;
		int rawHits = 0;

		for (int index = 0; index < itemSampleCount; index++)
		{
			const size_t itemOffset = static_cast<size_t>(index) * largestStride;

			if (hasImageVtable(ObjectsManager::itemObjectPointer(items.data() + itemOffset, packedLayout)))
				packedHits++;

			if (hasImageVtable(pointerAt(itemOffset + 8)))
				rawHits++;
		}

		if (packedHits >= 4 && (!best || packedHits > best->vtableHits))
			best = Candidate{ packedHits, itemSampleCount, largestStride, 8 };

		if (!best || best->validRun < 4)
			return false;

		layout.itemStride = best->stride;
		layout.objectPointerOffset = best->objectOffset;
		layout.packedItems = best->stride == largestStride && best->objectOffset == 8 && packedHits >= 4 && packedHits > rawHits;

		return true;
	}

	bool detectObjectArray(const uint64_t gObjects, ObjectArrayLayout& layout)
	{
		auto candidate = layout;

		const auto objectsAddress = Memory::read<uint64_t>(gObjects);
		const auto firstChunk = isPlausiblePointer(objectsAddress) ? Memory::read<uint64_t>(objectsAddress) : 0;

		uint64_t firstItems = 0;

		if (isPlausiblePointer(firstChunk) && detectChunkedHeader(gObjects, candidate))
			firstItems = firstChunk;
		else if (detectFlatHeader(gObjects, candidate))
			firstItems = objectsAddress;
		else
			return false;

		if (!detectItemLayout(firstItems, candidate))
		{
			Logger::log(LogLevel::Warning, "LAYOUT", "Could not detect the FUObjectItem layout; keeping stride 0x%X with UObject* at +0x%X", candidate.itemStride,
			            candidate.objectPointerOffset);
		}

		layout = candidate;
		return true;
	}

	std::vector<uint64_t> sampleObjects(const uint64_t gObjects, const ObjectArrayLayout& layout)
	{
		const auto numElements = Memory::read<int32_t>(gObjects + layout.numElementsOffset);
		const auto objectsAddress = Memory::read<uint64_t>(gObjects + layout.objectsOffset);

		if (numElements <= 0 || numElements > maxObjectCount || !isPlausiblePointer(objectsAddress) || layout.elementsPerChunk <= 0)
			return {};

		std::vector<uint64_t> chunks;

		if (layout.chunked)
		{
			chunks.resize(static_cast<size_t>((numElements + layout.elementsPerChunk - 1) / layout.elementsPerChunk));
			Memory::read(reinterpret_cast<const void*>(objectsAddress), chunks.data(), chunks.size() * sizeof(uint64_t));
		}

		const int sampleCount = std::min(numElements, objectSampleCount);
		const size_t itemReadSize = std::max<size_t>({ static_cast<size_t>(layout.itemStride), static_cast<size_t>(layout.objectPointerOffset) + 8, 12 });

		std::vector<uint8_t> item(itemReadSize);

		std::vector<uint64_t> objects;
		objects.reserve(static_cast<size_t>(sampleCount));

		for (int sample = 0; sample < sampleCount; sample++)
		{
			const int64_t index = static_cast<int64_t>(sample) * numElements / sampleCount;

			uint64_t itemAddress = objectsAddress + static_cast<uint64_t>(index) * layout.itemStride;

			if (layout.chunked)
			{
				const auto chunk = chunks[static_cast<size_t>(index / layout.elementsPerChunk)];
				if (!isPlausiblePointer(chunk))
					continue;

				itemAddress = chunk + static_cast<uint64_t>(index % layout.elementsPerChunk) * layout.itemStride;
			}

			Memory::read(reinterpret_cast<const void*>(itemAddress), item.data(), item.size());

			const auto objectAddress = ObjectsManager::itemObjectPointer(item.data(), layout);

			if (isPlausiblePointer(objectAddress))
				objects.push_back(objectAddress);
		}

		return objects;
	}

	std::vector<uint32_t> readComparisonIndices(const std::vector<uint64_t>& objects, const int nameOffset)
	{
		std::vector<uint32_t> comparisonIndices;

		for (const auto objectAddress : objects)
		{
			if (comparisonIndices.size() >= comparisonIndexSampleCount)
				break;

			const auto comparisonIndex = Memory::read<uint32_t>(objectAddress + nameOffset);

			if (comparisonIndex > 0 && comparisonIndex <= 0x3FFFFFFF)
				comparisonIndices.push_back(comparisonIndex);
		}

		return comparisonIndices;
	}

	void detectNameFlags(const std::vector<uint64_t>& objects)
	{
		const int sampleCount = static_cast<int>(objects.size());

		if (sampleCount < 50)
		{
			Logger::log(LogLevel::Warning, "LAYOUT", "Too few objects (%d) to detect the FName flags; keeping them", sampleCount);
			return;
		}

		const int nameOffset = UnrealLayout::computeLayouts(UnrealLayout::currentSettings()).Object.NamePrivate;

		int outerAfterEightBytes = 0;
		int outerAfterSixteenBytes = 0;
		int matchingSecondIndex = 0;
		int smallSecondValue = 0;

		for (const auto objectAddress : objects)
		{
			std::array<uint8_t, 0x18> nameBytes{};
			Memory::read(reinterpret_cast<const void*>(objectAddress + nameOffset), nameBytes.data(), nameBytes.size());

			uint32_t firstIndex = 0;
			uint32_t secondValue = 0;
			uint64_t outerAfterEight = 0;
			uint64_t outerAfterSixteen = 0;

			std::memcpy(&firstIndex, nameBytes.data(), sizeof(firstIndex));
			std::memcpy(&secondValue, nameBytes.data() + 4, sizeof(secondValue));
			std::memcpy(&outerAfterEight, nameBytes.data() + 8, sizeof(outerAfterEight));
			std::memcpy(&outerAfterSixteen, nameBytes.data() + 16, sizeof(outerAfterSixteen));

			if (hasImageVtable(outerAfterEight))
				outerAfterEightBytes++;

			if (hasImageVtable(outerAfterSixteen))
				outerAfterSixteenBytes++;

			if (firstIndex == secondValue)
				matchingSecondIndex++;

			if (secondValue >= 1 && secondValue <= 4)
				smallSecondValue++;
		}

		if (std::max(outerAfterEightBytes, outerAfterSixteenBytes) < sampleCount / 2)
		{
			Logger::log(LogLevel::Warning, "LAYOUT", "Could not confirm the FName size from UObject::Outer (%d and %d of %d objects); keeping the FName flags",
			            outerAfterEightBytes, outerAfterSixteenBytes, sampleCount);
			return;
		}

		const bool supportsOutlineNumber = EngineSettings::_UE_VERSION >= UE_5_01;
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

		const bool flagsChanged = casePreserving != (EngineSettings::_WITH_CASE_PRESERVING_NAME != 0) || outlineNumber != (EngineSettings::_UE_FNAME_OUTLINE_NUMBER != 0);

		if (flagsChanged)
		{
			Logger::log(LogLevel::Info, "LAYOUT", "FName flags changed: WITH_CASE_PRESERVING_NAME=%d, UE_FNAME_OUTLINE_NUMBER=%d", casePreserving, outlineNumber);
		}

		EngineSettings::_WITH_CASE_PRESERVING_NAME = casePreserving;
		EngineSettings::_UE_FNAME_OUTLINE_NUMBER = outlineNumber;
	}

	std::string describeLayouts()
	{
		const auto& names = EngineSettings::_NAME_POOL_LAYOUT;
		const auto& objects = EngineSettings::_OBJECT_ARRAY_LAYOUT;

		char namesText[160] = { 0 };

		if (EngineSettings::_UE_VERSION < UE_4_23)
			Platform::formatTo(namesText, "Names: legacy entries with the name at +0x%X", names.legacyNameOffset);
		else
			Platform::formatTo(namesText, "Names: Blocks at +0x%X, header +0x%X, length >> %d, stride %d, %d block bits", names.blocksOffset, names.entryHeaderOffset,
			                   names.lengthShift, names.entryStride, names.blockBits);

		char objectsText[160] = { 0 };

		if (objects.chunked)
			Platform::formatTo(objectsText, "Objects: chunked, %d per chunk, item 0x%X with UObject* at +0x%X%s", objects.elementsPerChunk, objects.itemStride,
			                   objects.objectPointerOffset, objects.packedItems ? " (packed)" : "");
		else
			Platform::formatTo(objectsText, "Objects: flat, item 0x%X with UObject* at +0x%X%s", objects.itemStride, objects.objectPointerOffset,
			                   objects.packedItems ? " (packed)" : "");

		char flagsText[96] = { 0 };
		Platform::formatTo(flagsText, "FName: case preserving %s, outline number %s", EngineSettings::_WITH_CASE_PRESERVING_NAME ? "on" : "off",
		                   EngineSettings::_UE_FNAME_OUTLINE_NUMBER ? "on" : "off");

		return std::string(namesText) + ". " + objectsText + ". " + flagsText + ".";
	}
}

bool LayoutDetection::run()
{
	if (Memory::getStatus() != Memory::MemoryStatus::loaded)
	{
		lastSummary = "Load the game to detect the layouts.";
		return false;
	}

	const bool detectNames = EngineSettings::_AUTO_DETECT_NAME_LAYOUT;
	const bool detectObjects = EngineSettings::_AUTO_DETECT_OBJECT_LAYOUT;

	if (!detectNames && !detectObjects)
	{
		lastSummary = "Auto-detection is off for both layouts.";
		return false;
	}

	const uint64_t gObjects = EngineCore::getOffsetAddress(EngineCore::getOffsetForName("OFFSET_GOBJECTS"));
	const uint64_t gNames = EngineCore::findGNames();

	std::string failures;

	if (detectObjects)
	{
		auto objectLayout = EngineSettings::_OBJECT_ARRAY_LAYOUT;

		if (gObjects && detectObjectArray(gObjects, objectLayout))
			EngineSettings::_OBJECT_ARRAY_LAYOUT = objectLayout;
		else
			failures += " object array";
	}

	const auto objects = gObjects ? sampleObjects(gObjects, EngineSettings::_OBJECT_ARRAY_LAYOUT) : std::vector<uint64_t>{};

	if (detectNames)
	{
		auto nameLayout = EngineSettings::_NAME_POOL_LAYOUT;
		std::vector<int> validatedStrides;

		if (!gNames)
		{
			failures += " name pool";
		}
		else if (EngineSettings::_UE_VERSION < UE_4_23)
		{
			if (!detectLegacyNames(gNames, nameLayout))
				failures += " name pool";
		}
		else if (detectNamePool(gNames, nameLayout, validatedStrides))
		{
			const int nameOffset = UnrealLayout::computeLayouts(UnrealLayout::currentSettings()).Object.NamePrivate;

			refineNamePool(gNames, nameLayout, validatedStrides, readComparisonIndices(objects, nameOffset));
		}
		else
		{
			failures += " name pool";
		}

		EngineSettings::_NAME_POOL_LAYOUT = nameLayout;

		detectNameFlags(objects);
	}

	UnrealLayout::build();
	EngineSettings::saveUserSettings();

	lastSummary = describeLayouts();

	if (!failures.empty())
		lastSummary += " Not detected:" + failures + ", kept the previous values.";

	Logger::log(failures.empty() ? LogLevel::Info : LogLevel::Warning, "LAYOUT", "%s", lastSummary.c_str());

	return failures.empty();
}

void LayoutDetection::onEngineOptionsChanged(const bool versionChanged)
{
	if (Memory::getStatus() == Memory::MemoryStatus::loaded)
	{
		if (versionChanged)
			run();

		return;
	}

	if (EngineSettings::_AUTO_DETECT_NAME_LAYOUT)
		EngineSettings::_NAME_POOL_LAYOUT = EngineSettings::defaultNamePoolLayout();

	if (EngineSettings::_AUTO_DETECT_OBJECT_LAYOUT)
		EngineSettings::_OBJECT_ARRAY_LAYOUT = EngineSettings::defaultObjectArrayLayout();
}

const std::string& LayoutDetection::getLastSummary()
{
	return lastSummary;
}
