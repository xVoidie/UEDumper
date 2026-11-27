#pragma once

#include "Common/Common.hpp"
#include "Engine/Core/EngineStructs.hpp"
#include "Memory/Memory.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <vector>

namespace Reflection
{
	inline constexpr int maxArrayElements = 10'000'000;
	inline constexpr int maxContainerSlots = 16 * 1024 * 1024;
	inline constexpr int maxContainerElementSize = 2 * 1024 * 1024;
	inline constexpr int arrayHeaderSize = 16;
	inline constexpr int sparseHeaderSize = 56;
	inline constexpr int sparseContainerSize = 80;

	struct ArrayHeader
	{
		uint64_t data = 0;
		int32_t count = 0;
		int32_t capacity = 0;

		[[nodiscard]] bool isSane() const
		{
			return count >= 0 && capacity >= count && count <= maxArrayElements && capacity <= maxArrayElements && (capacity == 0 || data != 0);
		}
	};

	struct SparseHeader
	{
		ArrayHeader slots;
		uint64_t allocationFlags = 0;
		int32_t count = 0;
	};

	struct SparseLayout
	{
		int stride = 0;
		int valueOffset = 0;
	};

	[[nodiscard]] std::optional<ArrayHeader> parseArrayHeader(std::span<const std::byte> bytes);

	[[nodiscard]] std::optional<ArrayHeader> readArrayHeader(uint64_t address);

	[[nodiscard]] std::optional<SparseHeader> parseSparseHeader(std::span<const std::byte> bytes, uint64_t address);

	[[nodiscard]] std::optional<SparseHeader> readSparseHeader(uint64_t address);

	[[nodiscard]] std::optional<SparseLayout> sparseLayout(const fieldType& containerType);

	[[nodiscard]] int allocationFlagsSize(int slotCount);

	[[nodiscard]] bool isSlotAllocated(std::span<const std::byte> allocationFlags, int slotIndex);

	[[nodiscard]] std::string decodeUtf16(std::span<const std::byte> bytes);

	template <typename ElementType>
	class RawArrayView
	{
		static_assert(std::is_trivially_copyable_v<ElementType>, "RawArrayView elements must be trivially copyable");

	public:
		RawArrayView() = default;

		explicit RawArrayView(const uint64_t address)
		{
			if (const auto arrayHeader = readArrayHeader(address))
				header = *arrayHeader;
		}

		[[nodiscard]] bool isValid() const { return header.data != 0 && header.count > 0; }

		[[nodiscard]] bool isValidIndex(const int32_t index) const { return isValid() && index >= 0 && index < header.count; }

		[[nodiscard]] int32_t num() const { return header.count; }

		[[nodiscard]] int32_t max() const { return header.capacity; }

		[[nodiscard]] uint64_t getData() const { return header.data; }

		[[nodiscard]] ElementType get(const int32_t index) const
		{
			if (!isValidIndex(index))
				return {};

			return Memory::read<ElementType>(header.data + static_cast<uint64_t>(index) * sizeof(ElementType));
		}

		[[nodiscard]] ElementType operator[](const int32_t index) const { return get(index); }

		[[nodiscard]] std::vector<ElementType> readAll() const
		{
			if (!isValid())
				return {};

			std::vector<ElementType> elements(header.count);
			Memory::read(reinterpret_cast<const void*>(header.data), elements.data(), elements.size() * sizeof(ElementType));

			return elements;
		}

	private:
		ArrayHeader header;
	};
}
