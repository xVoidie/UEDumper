#include "Core/Detection/ObjectArrayDetection.hpp"

#include "Core/Base/Logger.hpp"
#include "Core/Detection/PointerValidation.hpp"
#include "Core/ObjectArray/ObjectArray.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <span>
#include <tuple>
#include <utility>

namespace
{
	constexpr int itemSampleCount = 128;
	constexpr int objectSampleCount = 2048;
	constexpr int maxObjectCount = 5000000;
	constexpr int flatSampleCount = 24;
}

bool ObjectArrayDetection::HasImageVtable(const Process& process, const uint64_t objectAddress)
{
	if (!PointerValidation::IsPlausiblePointer(objectAddress))
		return false;

	const auto vtable = process.Read<uint64_t>(objectAddress);

	return process.MainModule().size ? process.IsInsideGameModule(vtable) : PointerValidation::IsPlausiblePointer(vtable);
}

bool ObjectArrayDetection::DetectChunkedHeader(const Process& process, const uint64_t gObjects, ObjectArrayLayout& layout)
{
	std::array<uint8_t, 0x40> header{};
	process.Read(gObjects, header.data(), header.size());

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
				layout.inlineChunks = false;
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

bool ObjectArrayDetection::DetectInlineChunks(const Process& process, const uint64_t gObjects, ObjectArrayLayout& layout)
{
	constexpr int inlineChunkCount = 512;
	constexpr int inlineElementsPerChunk = 0x4000;
	constexpr int numElementsOffset = inlineChunkCount * 8;
	constexpr int numChunksOffset = numElementsOffset + 4;

	const auto numElements = process.Read<int32_t>(gObjects + numElementsOffset);
	const auto numChunks = process.Read<int32_t>(gObjects + numChunksOffset);

	if (numElements <= 0 || numElements > inlineChunkCount * inlineElementsPerChunk)
		return false;

	if (numChunks != (numElements + inlineElementsPerChunk - 1) / inlineElementsPerChunk)
		return false;

	std::array<uint64_t, inlineChunkCount> chunks{};
	process.Read(gObjects, chunks.data(), chunks.size() * sizeof(uint64_t));

	const auto usedChunks = std::span(chunks).first(static_cast<size_t>(numChunks));

	if (!std::ranges::all_of(usedChunks, PointerValidation::IsPlausiblePointer))
		return false;

	if (numChunks < inlineChunkCount && chunks[static_cast<size_t>(numChunks)] != 0)
		return false;

	layout.chunked = true;
	layout.inlineChunks = true;
	layout.objectsOffset = 0;
	layout.numElementsOffset = numElementsOffset;
	layout.maxElementsOffset = numElementsOffset;
	layout.numChunksOffset = numChunksOffset;
	layout.maxChunksOffset = numChunksOffset;
	layout.elementsPerChunk = inlineElementsPerChunk;

	return true;
}

bool ObjectArrayDetection::DetectFlatHeader(const Process& process, const uint64_t gObjects, ObjectArrayLayout& layout)
{
	struct FlatHeader
	{
		int numElementsOffset = 0;
		int maxElementsOffset = 0;
		int objectsOffset = 0;
	};

	constexpr std::array<FlatHeader, 4> flatHeaders{ {
		{ 0x0C, 0x08, 0x00 },
		{ 0x08, 0x0C, 0x00 },
		{ 0x04, 0x00, 0x1C },
		{ -0x04, -0x08, 0x00 },
	} };

	std::optional<std::pair<int, FlatHeader>> best;

	for (const auto& header : flatHeaders)
	{
		const auto numElements = process.Read<int32_t>(gObjects + header.numElementsOffset);
		const auto maxElements = process.Read<int32_t>(gObjects + header.maxElementsOffset);

		if (numElements <= 0 || numElements > maxObjectCount || maxElements <= 0 || maxElements > maxObjectCount || numElements > maxElements)
			continue;

		const auto items = process.Read<uint64_t>(gObjects + header.objectsOffset) ^ layout.pointerXorKey;
		if (!PointerValidation::IsPlausiblePointer(items))
			continue;

		std::array<uint64_t, flatSampleCount * 3> samples{};
		process.Read(items, samples.data(), samples.size() * sizeof(uint64_t));

		const int sampledItems = std::min(numElements, flatSampleCount);
		int validPointers = 0;

		for (int index = 0; index < sampledItems; index++)
		{
			if (PointerValidation::IsPlausiblePointer(samples[static_cast<size_t>(index) * 3]))
				validPointers++;
		}

		if (!best || validPointers > best->first)
			best = std::pair(validPointers, header);
	}

	if (!best)
		return false;

	layout.chunked = false;
	layout.inlineChunks = false;
	layout.objectsOffset = best->second.objectsOffset;
	layout.maxElementsOffset = best->second.maxElementsOffset;
	layout.numElementsOffset = best->second.numElementsOffset;

	return true;
}

bool ObjectArrayDetection::DetectItemLayout(const Process& process, const uint64_t firstItems, ObjectArrayLayout& layout)
{
	constexpr int packedStride = 32;
	constexpr int largestStride = 40;

	std::vector<uint8_t> items(static_cast<size_t>(itemSampleCount) * largestStride);
	process.Read(firstItems, items.data(), items.size());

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

	for (const int stride : { 8, 16, 20, 24, 32, 40 })
	{
		for (const int objectOffset : { 0, 8, 16 })
		{
			if (objectOffset + 8 > stride)
				continue;

			Candidate candidate{ 0, 0, stride, objectOffset };

			for (int index = 0; index < itemSampleCount; index++)
			{
				const auto objectAddress = pointerAt(static_cast<size_t>(index) * stride + objectOffset);
				const bool isObjectSlot = objectAddress == 0 || (PointerValidation::IsPlausiblePointer(objectAddress) && !process.IsInsideGameModule(objectAddress));

				if (!isObjectSlot)
					break;

				candidate.validRun++;

				if (HasImageVtable(process, objectAddress))
					candidate.vtableHits++;
			}

			if (!best || std::tie(candidate.vtableHits, candidate.validRun) > std::tie(best->vtableHits, best->validRun))
				best = candidate;
		}
	}

	auto packedLayout = layout;
	packedLayout.itemStride = packedStride;
	packedLayout.packedItems = true;

	int packedHits = 0;
	int rawHits = 0;

	for (int index = 0; index < itemSampleCount; index++)
	{
		const size_t itemOffset = static_cast<size_t>(index) * packedStride;

		if (HasImageVtable(process, ObjectArray::DecodeItem(items.data() + itemOffset, packedLayout)))
			packedHits++;

		if (HasImageVtable(process, pointerAt(itemOffset + 8)))
			rawHits++;
	}

	if (packedHits >= 4 && (!best || packedHits > best->vtableHits))
		best = Candidate{ packedHits, itemSampleCount, packedStride, 8 };

	if (!best || best->validRun < 4)
		return false;

	layout.itemStride = best->stride;
	layout.objectPointerOffset = best->objectOffset;
	layout.packedItems = best->stride == packedStride && best->objectOffset == 8 && packedHits >= 4 && packedHits > rawHits;

	return true;
}

std::optional<uint64_t> ObjectArrayDetection::DetectArrayHeader(const Process& process, const uint64_t gObjects, ObjectArrayLayout& layout)
{
	const auto objectsAddress = process.Read<uint64_t>(gObjects) ^ layout.pointerXorKey;
	const auto firstChunk = PointerValidation::IsPlausiblePointer(objectsAddress) ? process.Read<uint64_t>(objectsAddress) : 0;

	if (DetectInlineChunks(process, gObjects, layout))
		return objectsAddress;

	if (PointerValidation::IsPlausiblePointer(firstChunk) && DetectChunkedHeader(process, gObjects, layout))
		return firstChunk + layout.chunkPadding;

	if (DetectFlatHeader(process, gObjects, layout))
		return process.Read<uint64_t>(gObjects + layout.objectsOffset) ^ layout.pointerXorKey;

	return std::nullopt;
}

bool ObjectArrayDetection::DetectObjectArray(const Process& process, const uint64_t gObjects, ObjectArrayLayout& layout)
{
	auto candidate = layout;

	const auto firstItems = DetectArrayHeader(process, gObjects, candidate);
	if (!firstItems)
		return false;

	if (!DetectItemLayout(process, *firstItems, candidate))
	{
		Logger::Log(LogLevel::Warning, "DETECTION", "Could not detect the FUObjectItem layout; keeping stride 0x%X with UObject* at +0x%X", candidate.itemStride,
		            candidate.objectPointerOffset);
	}

	layout = candidate;
	return true;
}

std::vector<uint64_t> ObjectArrayDetection::SampleObjects(const Process& process, const uint64_t gObjects, const ObjectArrayLayout& layout)
{
	const auto numElements = process.Read<int32_t>(gObjects + layout.numElementsOffset);
	const auto objectsAddress = ObjectArray::ListAddress(process, gObjects, layout);

	if (numElements <= 0 || numElements > maxObjectCount || !PointerValidation::IsPlausiblePointer(objectsAddress) || layout.elementsPerChunk <= 0)
		return {};

	std::vector<uint64_t> chunks;

	if (layout.chunked)
	{
		chunks.resize(static_cast<size_t>((numElements + layout.elementsPerChunk - 1) / layout.elementsPerChunk));
		process.Read(objectsAddress, chunks.data(), chunks.size() * sizeof(uint64_t));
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
			if (!PointerValidation::IsPlausiblePointer(chunk))
				continue;

			itemAddress = chunk + layout.chunkPadding + static_cast<uint64_t>(index % layout.elementsPerChunk) * layout.itemStride;
		}

		process.Read(itemAddress, item.data(), item.size());

		const auto objectAddress = ObjectArray::DecodeItem(item.data(), layout);

		if (PointerValidation::IsPlausiblePointer(objectAddress))
			objects.push_back(objectAddress);
	}

	return objects;
}
