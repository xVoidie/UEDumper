#pragma once

#include "Core/ObjectArray/ObjectArrayLayout.hpp"
#include "Core/System/Process.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace ObjectArrayDetection
{
	constexpr size_t itemSampleSize = 128 * 40;

	bool HasImageVtable(const Process& process, uint64_t objectAddress);

	bool DetectChunkedHeader(const Process& process, uint64_t gObjects, ObjectArrayLayout& layout);

	bool DetectInlineChunks(const Process& process, uint64_t gObjects, ObjectArrayLayout& layout);

	bool DetectFlatHeader(const Process& process, uint64_t gObjects, ObjectArrayLayout& layout);

	std::vector<uint64_t> ReadItemPointers(const Process& process, uint64_t firstItems);

	bool DetectItemLayout(const Process& process, uint64_t firstItems, ObjectArrayLayout& layout);

	std::optional<uint64_t> DetectArrayHeader(const Process& process, uint64_t gObjects, ObjectArrayLayout& layout);

	bool DetectObjectArray(const Process& process, uint64_t gObjects, ObjectArrayLayout& layout);

	std::vector<uint64_t> SampleObjects(const Process& process, uint64_t gObjects, const ObjectArrayLayout& layout);
}
