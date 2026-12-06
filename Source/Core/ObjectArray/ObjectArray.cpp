#include "Core/ObjectArray/ObjectArray.hpp"

#include <algorithm>
#include <cstring>
#include <format>

namespace
{
	constexpr int32_t minimumPlausibleObjects = 100;
	constexpr int32_t maximumPlausibleObjects = 50000000;
}

ObjectArray::ObjectArray(const Process& process, const uint64_t address, const ObjectArrayLayout& layout) : process(&process), address(address), layout(layout)
{
}

std::expected<ObjectArray, std::string> ObjectArray::Read(
    const Process& process, const uint64_t address, const ObjectArrayLayout& layout)
{
	if (!address)
		return std::unexpected("The GObjects address isn't set.");

	ObjectArray array(process, address, layout);

	array.objects = ListAddress(process, address, layout);
	array.maxElements = process.Read<int32_t>(address + layout.maxElementsOffset);
	array.numElements = process.Read<int32_t>(address + layout.numElementsOffset);

	if (layout.chunked)
		array.numChunks = process.Read<int32_t>(address + layout.numChunksOffset);

	if (!array.objects)
		return std::unexpected(std::format("GObjects at 0x{:X} has no object list. The GObjects offset is probably wrong.", address));

	if (array.numElements < minimumPlausibleObjects || array.numElements > maximumPlausibleObjects)
	{
		return std::unexpected(std::format(
		    "GObjects at 0x{:X} claims {} objects. The GObjects offset or the object array layout is probably wrong.",
		    address, array.numElements));
	}

	return array;
}

uint64_t ObjectArray::ListAddress(const Process& process, const uint64_t address, const ObjectArrayLayout& layout)
{
	if (layout.inlineChunks)
		return address + layout.objectsOffset;

	return process.Read<uint64_t>(address + layout.objectsOffset) ^ layout.pointerXorKey;
}

uint64_t ObjectArray::DecodeItem(const uint8_t* item, const ObjectArrayLayout& layout)
{
	if (layout.packedItems)
	{
		uint64_t flagsAndReferenceCount = 0;
		uint32_t objectPointerLow = 0;

		std::memcpy(&flagsAndReferenceCount, item, sizeof(flagsAndReferenceCount));
		std::memcpy(&objectPointerLow, item + 8, sizeof(objectPointerLow));

		const uint64_t objectPointerHigh = (flagsAndReferenceCount >> 32) & 0x1FFF;

		return objectPointerHigh << 35 | static_cast<uint64_t>(objectPointerLow) << 3;
	}

	uint64_t objectPointer = 0;
	std::memcpy(&objectPointer, item + layout.objectPointerOffset, sizeof(objectPointer));

	return objectPointer;
}

uint64_t ObjectArray::ItemAddress(const int32_t index) const
{
	if (!layout.chunked)
		return objects + static_cast<uint64_t>(index) * layout.itemStride;

	const int32_t chunkIndex = index / layout.elementsPerChunk;
	const int32_t withinChunkIndex = index % layout.elementsPerChunk;

	const auto chunk = process->Read<uint64_t>(objects + 8ull * chunkIndex);
	if (!chunk)
		return 0;

	return chunk + layout.chunkPadding + static_cast<uint64_t>(withinChunkIndex) * layout.itemStride;
}

uint64_t ObjectArray::ObjectAddress(const int32_t index) const
{
	if (index < 0 || index >= numElements)
		return 0;

	const uint64_t item = ItemAddress(index);
	if (!item)
		return 0;

	std::vector<uint8_t> itemBytes(static_cast<size_t>(layout.itemStride));
	process->Read(item, itemBytes.data(), itemBytes.size());

	return DecodeItem(itemBytes.data(), layout);
}

std::vector<uint64_t> ObjectArray::ReadAllObjectAddresses() const
{
	const auto itemStride = static_cast<size_t>(layout.itemStride);

	std::vector<uint8_t> items(static_cast<size_t>(numElements) * itemStride);

	if (!layout.chunked)
	{
		process->Read(objects, items.data(), items.size());
	}
	else
	{
		const int32_t chunkCount = (numElements + layout.elementsPerChunk - 1) / layout.elementsPerChunk;

		std::vector<uint64_t> chunks(static_cast<size_t>(chunkCount));
		process->Read(objects, chunks.data(), chunks.size() * sizeof(uint64_t));

		for (int32_t chunkIndex = 0; chunkIndex < chunkCount; chunkIndex++)
		{
			const int32_t firstIndex = chunkIndex * layout.elementsPerChunk;
			const int32_t itemCount = std::min(layout.elementsPerChunk, numElements - firstIndex);

			if (!chunks[chunkIndex])
				continue;

			process->Read(
			    chunks[chunkIndex] + layout.chunkPadding, items.data() + firstIndex * itemStride, itemCount * itemStride);
		}
	}

	std::vector<uint64_t> objectAddresses(static_cast<size_t>(numElements));

	for (int32_t index = 0; index < numElements; index++)
		objectAddresses[index] = DecodeItem(items.data() + index * itemStride, layout);

	return objectAddresses;
}
