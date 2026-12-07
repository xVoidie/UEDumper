#pragma once

#include "Core/Live/Containers.hpp"
#include "Core/Live/Layout.hpp"

#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <vector>

class Engine;

namespace Live
{
	class ValueReader;
	class StructValue;
	class StructArrayView;
	class EnumValue;

	using SnapshotStorage = std::shared_ptr<const std::vector<std::byte>>;

	inline constexpr int maxStringLength = 1024;

	struct WeakObjectReference
	{
		int32_t objectIndex = 0;
		int32_t serialNumber = 0;
	};

	struct TextLayout
	{
		int dataOffset = 0;
		int textOffset = 0x28;
		int lengthOffset = 0x30;
	};

	class FieldValue
	{
	public:
		FieldValue() = default;

		[[nodiscard]] bool IsValid() const;

		[[nodiscard]] explicit operator bool() const { return IsValid(); }

		[[nodiscard]] const Reflection::Member* GetInfo() const { return IsValid() ? &info : nullptr; }

		[[nodiscard]] const std::string& GetName() const { return info.name; }

		[[nodiscard]] std::string GetTypeName() const { return info.type.ToCpp(false); }

		[[nodiscard]] int GetOffset() const { return info.offset; }

		[[nodiscard]] int GetSize() const;

		[[nodiscard]] uint64_t GetAddress() const { return IsValid() ? address : 0; }

		[[nodiscard]] bool IsPadding() const { return info.missed; }

		[[nodiscard]] bool IsStruct() const;

		[[nodiscard]] bool IsEnum() const;

		[[nodiscard]] std::span<const std::byte> GetBytes() const;

		template <typename T>
		[[nodiscard]] std::optional<T> TryAs() const
		{
			static_assert(std::is_trivially_copyable_v<T>, "Field values can only be copied into trivially-copyable types");

			if (!IsValid() || sizeof(T) > static_cast<size_t>(GetSize()))
				return std::nullopt;

			if constexpr (std::is_same_v<std::remove_cv_t<T>, bool>)
			{
				if (info.isBit)
				{
					const auto byte = std::to_integer<uint8_t>((*storage)[storageOffset]);
					return (byte & (1 << info.bitOffset)) != 0;
				}
			}

			T value{};
			std::memcpy(&value, storage->data() + storageOffset, sizeof(T));

			return value;
		}

		template <typename T>
		[[nodiscard]] T As() const
		{
			if (const auto value = TryAs<T>())
				return *value;

			return T{};
		}

		[[nodiscard]] StructValue AsStruct() const;

		[[nodiscard]] StructArrayView AsStructArray() const;

		[[nodiscard]] EnumValue AsEnum() const;

		[[nodiscard]] std::string AsString() const;

		[[nodiscard]] WeakObjectReference AsWeakObject() const;

		template <typename ElementType>
		[[nodiscard]] RawArrayView<ElementType> AsRawArray() const;

		[[nodiscard]] FieldValue GetAt(size_t index) const;

		[[nodiscard]] FieldValue Get(const std::string& memberName) const;

	private:
		friend class StructValue;

		FieldValue(const ValueReader* reader, SnapshotStorage storage, Reflection::Member info, size_t storageOffset, uint64_t address, StructLayoutMode layoutMode);

		const ValueReader* reader = nullptr;
		SnapshotStorage storage;
		Reflection::Member info;
		size_t storageOffset = 0;
		uint64_t address = 0;
		StructLayoutMode layoutMode = StructLayoutMode::IncludePadding;
	};

	class StructValue
	{
	public:
		StructValue() = default;

		[[nodiscard]] bool IsValid() const;

		[[nodiscard]] explicit operator bool() const { return IsValid(); }

		[[nodiscard]] const Reflection::Struct* GetInfo() const { return IsValid() ? info : nullptr; }

		[[nodiscard]] std::string GetName() const { return info ? info->cppName : std::string(); }

		[[nodiscard]] int GetSize() const;

		[[nodiscard]] uint64_t GetAddress() const { return IsValid() ? address : 0; }

		[[nodiscard]] StructLayoutMode GetLayoutMode() const { return layoutMode; }

		[[nodiscard]] std::span<const std::byte> GetBytes() const;

		[[nodiscard]] size_t GetFieldCount() const;

		[[nodiscard]] size_t GetReflectedFieldCount() const;

		[[nodiscard]] std::vector<Reflection::Member> GetFields() const;

		[[nodiscard]] FieldValue GetAt(size_t index) const;

		[[nodiscard]] FieldValue Get(const std::string& memberName) const;

		template <typename T>
		[[nodiscard]] std::optional<T> TryAs() const
		{
			static_assert(std::is_trivially_copyable_v<T>, "Struct snapshots can only be copied into trivially-copyable types");

			if (!IsValid() || sizeof(T) > static_cast<size_t>(GetSize()))
				return std::nullopt;

			T value{};
			std::memcpy(&value, storage->data() + storageOffset, sizeof(T));

			return value;
		}

		template <typename T>
		[[nodiscard]] T As() const
		{
			if (const auto value = TryAs<T>())
				return *value;

			return T{};
		}

	private:
		friend class FieldValue;
		friend class ValueReader;

		StructValue(const ValueReader* reader, SnapshotStorage storage, const Reflection::Struct* info, size_t storageOffset, uint64_t address, StructLayoutMode layoutMode);

		[[nodiscard]] FieldValue MakeField(Reflection::Member member) const;

		const ValueReader* reader = nullptr;
		SnapshotStorage storage;
		const Reflection::Struct* info = nullptr;
		size_t storageOffset = 0;
		uint64_t address = 0;
		StructLayoutMode layoutMode = StructLayoutMode::IncludePadding;
	};

	class StructArrayView
	{
	public:
		StructArrayView() = default;

		[[nodiscard]] static StructArrayView Create(const ValueReader& reader, uint64_t arrayAddress, const Reflection::FieldType& arrayType, StructLayoutMode layoutMode);

		[[nodiscard]] bool IsValid() const;

		[[nodiscard]] bool IsValidIndex(int32_t index) const;

		[[nodiscard]] int32_t Num() const { return header.count; }

		[[nodiscard]] int32_t Max() const { return header.capacity; }

		[[nodiscard]] uint64_t GetDataPtr() const { return header.data; }

		[[nodiscard]] std::string GetElementTypeName() const { return elementInfo ? elementInfo->cppName : std::string(); }

		[[nodiscard]] StructValue Get(int32_t index) const;

		[[nodiscard]] std::vector<StructValue> ReadAll() const;

		void ForEach(const std::function<void(const StructValue&, int32_t)>& callback) const;

	private:
		StructArrayView(const ValueReader* reader, const ArrayHeader& header, int elementSize, const Reflection::Struct* elementInfo, StructLayoutMode layoutMode);

		const ValueReader* reader = nullptr;
		ArrayHeader header;
		int elementSize = 0;
		const Reflection::Struct* elementInfo = nullptr;
		StructLayoutMode layoutMode = StructLayoutMode::IncludePadding;
	};

	class EnumValue
	{
	public:
		EnumValue() = default;

		EnumValue(const ValueReader& reader, std::string enumName, uint64_t rawValue, int size, uint64_t address);

		[[nodiscard]] bool IsValid() const { return size != 0; }

		[[nodiscard]] explicit operator bool() const { return IsValid(); }

		[[nodiscard]] const Reflection::Enum* GetInfo() const;

		[[nodiscard]] const std::string& GetEnumName() const { return enumName; }

		[[nodiscard]] int64_t GetValue() const { return value; }

		[[nodiscard]] int GetSize() const { return size; }

		[[nodiscard]] uint64_t GetAddress() const { return address; }

		[[nodiscard]] std::string GetName() const;

		[[nodiscard]] std::string ToString() const;

		template <typename E>
		    requires std::is_enum_v<E>
		[[nodiscard]] E As() const
		{
			return static_cast<E>(static_cast<std::underlying_type_t<E>>(value));
		}

	private:
		const ValueReader* reader = nullptr;
		std::string enumName;
		int64_t value = 0;
		int size = 0;
		uint64_t address = 0;
	};

	[[nodiscard]] std::string EnumNameOf(const Reflection::FieldType& type);

	class ValueReader
	{
	public:
		ValueReader(Engine& engine, const Reflection::Database& database);

		[[nodiscard]] const Layout& GetLayout() const { return layout; }

		[[nodiscard]] const Process& GetProcess() const;

		[[nodiscard]] StructValue ReadStruct(uint64_t structAddress, const Reflection::Struct* structure, StructLayoutMode layoutMode = StructLayoutMode::IncludePadding) const;

		[[nodiscard]] StructValue ReadStruct(uint64_t structAddress, const std::string& structName, StructLayoutMode layoutMode = StructLayoutMode::IncludePadding) const;

		[[nodiscard]] StructValue ReadStructProperty(uint64_t objectAddress, const std::string& className, const std::string& memberName,
		                                             StructLayoutMode layoutMode = StructLayoutMode::IncludePadding) const;

		[[nodiscard]] StructArrayView ReadStructArrayProperty(uint64_t objectAddress, const std::string& className, const std::string& memberName,
		                                                      StructLayoutMode layoutMode = StructLayoutMode::IncludePadding) const;

		[[nodiscard]] EnumValue ReadEnum(uint64_t enumAddress, const std::string& enumName, int size = 0) const;

		[[nodiscard]] EnumValue ReadEnumProperty(uint64_t objectAddress, const std::string& className, const std::string& memberName) const;

		[[nodiscard]] TextLayout GetTextLayout() const;

		[[nodiscard]] std::string ReadFString(uint64_t address, int maxLength = maxStringLength) const;

		[[nodiscard]] std::string ReadFText(uint64_t address, int maxLength = maxStringLength) const;

		[[nodiscard]] std::string ReadFName(uint64_t address) const;

		[[nodiscard]] std::string DecodeFName(std::span<const std::byte> nameBytes, uint64_t address) const;

		[[nodiscard]] WeakObjectReference ReadWeakObject(uint64_t address) const;

		[[nodiscard]] std::string ReadUtf16(uint64_t address, int length) const;

	private:
		Engine& engine;
		Layout layout;
	};

	template <typename ElementType>
	RawArrayView<ElementType> FieldValue::AsRawArray() const
	{
		if (!IsValid() || info.type.kind != PropertyKind::ArrayProperty)
			return {};

		return RawArrayView<ElementType>(reader->GetProcess(), address);
	}
}
