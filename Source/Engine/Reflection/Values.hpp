#pragma once

#include "Common/Common.hpp"
#include "Engine/Core/EngineStructs.hpp"
#include "Engine/Reflection/Containers.hpp"
#include "Engine/Reflection/Reflection.hpp"

#include <cstring>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <vector>

namespace Reflection
{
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

		[[nodiscard]] bool isValid() const;

		[[nodiscard]] explicit operator bool() const { return isValid(); }

		[[nodiscard]] const EngineStructs::Member* getInfo() const { return isValid() ? &info : nullptr; }

		[[nodiscard]] const std::string& getName() const { return info.name; }

		[[nodiscard]] std::string getTypeName() const { return info.type.stringify(false); }

		[[nodiscard]] int getOffset() const { return info.offset; }

		[[nodiscard]] int getSize() const;

		[[nodiscard]] uint64_t getAddress() const { return isValid() ? address : 0; }

		[[nodiscard]] bool isPadding() const { return info.missed; }

		[[nodiscard]] bool isStruct() const;

		[[nodiscard]] bool isEnum() const;

		[[nodiscard]] std::span<const std::byte> getBytes() const;

		template <typename T>
		[[nodiscard]] std::optional<T> tryAs() const
		{
			static_assert(std::is_trivially_copyable_v<T>, "Field values can only be copied into trivially-copyable types");

			if (!isValid() || sizeof(T) > static_cast<size_t>(getSize()))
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
		[[nodiscard]] T as() const
		{
			if (const auto value = tryAs<T>())
				return *value;

			return T{};
		}

		[[nodiscard]] StructValue asStruct() const;

		[[nodiscard]] StructArrayView asStructArray() const;

		[[nodiscard]] EnumValue asEnum() const;

		[[nodiscard]] std::string asString() const;

		[[nodiscard]] WeakObjectReference asWeakObject() const;

		template <typename ElementType>
		[[nodiscard]] RawArrayView<ElementType> asRawArray() const
		{
			if (!isValid() || info.type.propertyType != PropertyType::ArrayProperty)
				return {};

			return RawArrayView<ElementType>(address);
		}

		[[nodiscard]] FieldValue getAt(size_t index) const;

		[[nodiscard]] FieldValue get(const std::string& memberName) const;

	private:
		friend class StructValue;

		FieldValue(SnapshotStorage storage, EngineStructs::Member info, size_t storageOffset, uint64_t address, StructLayoutMode layoutMode);

		SnapshotStorage storage;
		EngineStructs::Member info;
		size_t storageOffset = 0;
		uint64_t address = 0;
		StructLayoutMode layoutMode = StructLayoutMode::IncludePadding;
	};

	class StructValue
	{
	public:
		StructValue() = default;

		[[nodiscard]] bool isValid() const;

		[[nodiscard]] explicit operator bool() const { return isValid(); }

		[[nodiscard]] const EngineStructs::Struct* getInfo() const { return isValid() ? info : nullptr; }

		[[nodiscard]] std::string getName() const { return info ? info->cppName : std::string(); }

		[[nodiscard]] int getSize() const;

		[[nodiscard]] uint64_t getAddress() const { return isValid() ? address : 0; }

		[[nodiscard]] StructLayoutMode getLayoutMode() const { return layoutMode; }

		[[nodiscard]] std::span<const std::byte> getBytes() const;

		[[nodiscard]] size_t getFieldCount() const;

		[[nodiscard]] size_t getReflectedFieldCount() const;

		[[nodiscard]] std::vector<EngineStructs::Member> getFields() const;

		[[nodiscard]] FieldValue getAt(size_t index) const;

		[[nodiscard]] FieldValue get(const std::string& memberName) const;

		template <typename T>
		[[nodiscard]] std::optional<T> tryAs() const
		{
			static_assert(std::is_trivially_copyable_v<T>, "Struct snapshots can only be copied into trivially-copyable types");

			if (!isValid() || sizeof(T) > static_cast<size_t>(getSize()))
				return std::nullopt;

			T value{};
			std::memcpy(&value, storage->data() + storageOffset, sizeof(T));

			return value;
		}

		template <typename T>
		[[nodiscard]] T as() const
		{
			if (const auto value = tryAs<T>())
				return *value;

			return T{};
		}

	private:
		friend class FieldValue;
		friend StructValue readStruct(uint64_t structAddress, const EngineStructs::Struct* struc, StructLayoutMode layoutMode);

		StructValue(SnapshotStorage storage, const EngineStructs::Struct* info, size_t storageOffset, uint64_t address, StructLayoutMode layoutMode);

		[[nodiscard]] FieldValue makeField(EngineStructs::Member member) const;

		SnapshotStorage storage;
		const EngineStructs::Struct* info = nullptr;
		size_t storageOffset = 0;
		uint64_t address = 0;
		StructLayoutMode layoutMode = StructLayoutMode::IncludePadding;
	};

	class StructArrayView
	{
	public:
		StructArrayView() = default;

		[[nodiscard]] static StructArrayView create(uint64_t arrayAddress, const fieldType& arrayType, StructLayoutMode layoutMode);

		[[nodiscard]] bool isValid() const;

		[[nodiscard]] bool isValidIndex(int32_t index) const;

		[[nodiscard]] int32_t num() const { return header.count; }

		[[nodiscard]] int32_t max() const { return header.capacity; }

		[[nodiscard]] uint64_t getDataPtr() const { return header.data; }

		[[nodiscard]] std::string getElementTypeName() const { return elementInfo ? elementInfo->cppName : std::string(); }

		[[nodiscard]] StructValue get(int32_t index) const;

		[[nodiscard]] std::vector<StructValue> readAll() const;

		void forEach(const std::function<void(const StructValue&, int32_t)>& callback) const;

	private:
		StructArrayView(const ArrayHeader& header, int elementSize, const EngineStructs::Struct* elementInfo, StructLayoutMode layoutMode);

		ArrayHeader header;
		int elementSize = 0;
		const EngineStructs::Struct* elementInfo = nullptr;
		StructLayoutMode layoutMode = StructLayoutMode::IncludePadding;
	};

	class EnumValue
	{
	public:
		EnumValue() = default;

		EnumValue(std::string enumName, uint64_t rawValue, int size, uint64_t address);

		[[nodiscard]] bool isValid() const { return size != 0; }

		[[nodiscard]] explicit operator bool() const { return isValid(); }

		[[nodiscard]] const EngineStructs::Enum* getInfo() const;

		[[nodiscard]] const std::string& getEnumName() const { return enumName; }

		[[nodiscard]] int64_t getValue() const { return value; }

		[[nodiscard]] int getSize() const { return size; }

		[[nodiscard]] uint64_t getAddress() const { return address; }

		[[nodiscard]] std::string getName() const;

		[[nodiscard]] std::string toString() const;

		template <typename E>
		    requires std::is_enum_v<E>
		[[nodiscard]] E as() const
		{
			return static_cast<E>(static_cast<std::underlying_type_t<E>>(value));
		}

	private:
		std::string enumName;
		int64_t value = 0;
		int size = 0;
		uint64_t address = 0;
	};

	[[nodiscard]] StructValue readStruct(uint64_t structAddress, const EngineStructs::Struct* struc, StructLayoutMode layoutMode = StructLayoutMode::IncludePadding);

	[[nodiscard]] StructValue readStruct(uint64_t structAddress, const std::string& structName, StructLayoutMode layoutMode = StructLayoutMode::IncludePadding);

	[[nodiscard]] StructValue readStructProperty(uint64_t objectAddress, const std::string& className, const std::string& memberName,
	                                             StructLayoutMode layoutMode = StructLayoutMode::IncludePadding);

	[[nodiscard]] StructArrayView readStructArrayProperty(uint64_t objectAddress, const std::string& className, const std::string& memberName,
	                                                      StructLayoutMode layoutMode = StructLayoutMode::IncludePadding);

	[[nodiscard]] EnumValue readEnum(uint64_t enumAddress, const std::string& enumName, int size = 0);

	[[nodiscard]] EnumValue readEnumProperty(uint64_t objectAddress, const std::string& className, const std::string& memberName);

	[[nodiscard]] std::string enumNameOf(const fieldType& type);

	[[nodiscard]] TextLayout textLayout();

	[[nodiscard]] std::string readFString(uint64_t address, int maxLength = maxStringLength);

	[[nodiscard]] std::string readFText(uint64_t address, int maxLength = maxStringLength);

	[[nodiscard]] std::string readFName(uint64_t address);

	[[nodiscard]] WeakObjectReference readWeakObject(uint64_t address);
}
