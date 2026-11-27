#include "Engine/Reflection/Containers.hpp"

#include "Engine/Reflection/Reflection.hpp"

#include <algorithm>
#include <array>
#include <cstring>

namespace
{
	template <typename T>
	T load(const std::span<const std::byte> bytes, const size_t offset)
	{
		T value{};
		std::memcpy(&value, bytes.data() + offset, sizeof(T));

		return value;
	}

	std::optional<int> align(const int size, const int alignment)
	{
		if (alignment <= 0 || alignment > 64 || (alignment & (alignment - 1)) || size < 0)
			return std::nullopt;

		return (size + alignment - 1) & ~(alignment - 1);
	}
}

std::optional<Reflection::ArrayHeader> Reflection::parseArrayHeader(const std::span<const std::byte> bytes)
{
	if (bytes.size() < arrayHeaderSize)
		return std::nullopt;

	const ArrayHeader header{ load<uint64_t>(bytes, 0), load<int32_t>(bytes, 8), load<int32_t>(bytes, 12) };
	if (!header.isSane())
		return std::nullopt;

	return header;
}

std::optional<Reflection::ArrayHeader> Reflection::readArrayHeader(const uint64_t address)
{
	if (!address)
		return std::nullopt;

	std::array<std::byte, arrayHeaderSize> bytes{};
	Memory::read(reinterpret_cast<const void*>(address), bytes.data(), bytes.size());

	return parseArrayHeader(bytes);
}

std::optional<Reflection::SparseHeader> Reflection::parseSparseHeader(const std::span<const std::byte> bytes, const uint64_t address)
{
	if (bytes.size() < sparseHeaderSize || !address)
		return std::nullopt;

	const auto data = load<uint64_t>(bytes, 0);
	const auto slotCount = load<int32_t>(bytes, 8);
	const auto capacity = load<int32_t>(bytes, 12);
	const auto secondaryFlags = load<uint64_t>(bytes, 32);
	const auto bitCount = load<int32_t>(bytes, 40);
	const auto maxBits = load<int32_t>(bytes, 44);
	const auto firstFreeIndex = load<int32_t>(bytes, 48);
	const auto freeCount = load<int32_t>(bytes, 52);

	const bool slotsValid = slotCount >= 0 && capacity >= slotCount && capacity <= maxContainerSlots && (capacity == 0 || data != 0);
	const bool flagsValid = bitCount == slotCount && maxBits >= bitCount && maxBits <= maxContainerSlots && (secondaryFlags != 0 || maxBits <= 128);
	const bool freeListValid = freeCount >= 0 && freeCount <= slotCount && (freeCount ? firstFreeIndex >= 0 && firstFreeIndex < slotCount : firstFreeIndex == -1);

	if (!slotsValid || !flagsValid || !freeListValid)
		return std::nullopt;

	return SparseHeader{ { data, slotCount, capacity }, secondaryFlags ? secondaryFlags : address + 16, slotCount - freeCount };
}

std::optional<Reflection::SparseHeader> Reflection::readSparseHeader(const uint64_t address)
{
	if (!address)
		return std::nullopt;

	std::array<std::byte, sparseHeaderSize> bytes{};
	Memory::read(reinterpret_cast<const void*>(address), bytes.data(), bytes.size());

	return parseSparseHeader(bytes, address);
}

std::optional<Reflection::SparseLayout> Reflection::sparseLayout(const fieldType& containerType)
{
	const bool isMap = containerType.propertyType == PropertyType::MapProperty;
	const size_t argumentCount = isMap ? 2 : 1;

	if (typeSize(containerType) != sparseContainerSize || containerType.subTypes.size() != argumentCount)
		return std::nullopt;

	const auto& keyType = containerType.subTypes[0];
	const auto keySize = typeSize(keyType);
	const auto keyAlignment = typeAlignment(keyType);

	if (keySize <= 0 || keySize > maxContainerElementSize || !align(keySize, keyAlignment))
		return std::nullopt;

	auto elementSize = keySize;
	auto elementAlignment = keyAlignment;
	int valueOffset = 0;

	if (isMap)
	{
		const auto& valueType = containerType.subTypes[1];
		const auto valueSize = typeSize(valueType);
		const auto valueAlignment = typeAlignment(valueType);
		const auto alignedValueOffset = align(keySize, valueAlignment);

		if (valueSize <= 0 || valueSize > maxContainerElementSize || !alignedValueOffset)
			return std::nullopt;

		valueOffset = *alignedValueOffset;
		elementSize = valueOffset + valueSize;
		elementAlignment = std::max(elementAlignment, valueAlignment);
	}

	const auto pairSize = align(elementSize, elementAlignment);
	const auto hashOffset = pairSize ? align(*pairSize, 4) : std::nullopt;
	const auto stride = hashOffset ? align(std::max(*hashOffset + 8, 8), std::max(elementAlignment, 4)) : std::nullopt;

	if (!stride || *stride > maxContainerElementSize)
		return std::nullopt;

	return SparseLayout{ *stride, valueOffset };
}

int Reflection::allocationFlagsSize(const int slotCount)
{
	return ((slotCount + 31) / 32) * 4;
}

bool Reflection::isSlotAllocated(const std::span<const std::byte> allocationFlags, const int slotIndex)
{
	const auto wordOffset = static_cast<size_t>(slotIndex / 32) * 4;
	if (slotIndex < 0 || wordOffset + 4 > allocationFlags.size())
		return false;

	return (load<uint32_t>(allocationFlags, wordOffset) >> (slotIndex % 32) & 1) != 0;
}

std::string Reflection::decodeUtf16(const std::span<const std::byte> bytes)
{
	std::vector<char16_t> text(bytes.size() / sizeof(char16_t));
	std::memcpy(text.data(), bytes.data(), text.size() * sizeof(char16_t));

	const auto terminator = std::ranges::find(text, u'\0');

	return utf16ToUtf8(text.data(), static_cast<size_t>(terminator - text.begin()));
}
