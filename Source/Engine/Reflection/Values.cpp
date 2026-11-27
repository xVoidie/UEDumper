#include "Engine/Reflection/Values.hpp"

#include "Engine/Core/EngineCore.hpp"
#include "Engine/Unreal/UnrealLayout.hpp"
#include "Memory/Memory.hpp"

#include <algorithm>

namespace
{
	int structSize(const EngineStructs::Struct* struc)
	{
		if (!struc)
			return 0;

		return struc->maxSize > 0 ? struc->maxSize : struc->size;
	}

	bool hasEnumValue(const EngineStructs::Enum& enumInfo, const int64_t value)
	{
		return std::ranges::any_of(enumInfo.members,
		                           [value](const std::pair<std::string, int>& entry)
		                           {
			                           return entry.second == value;
		                           });
	}

	int64_t decodeEnumValue(const EngineStructs::Enum* enumInfo, const uint64_t rawValue, const int size)
	{
		const auto bitCount = size * 8;
		const auto unsignedValue = static_cast<int64_t>(rawValue);

		if (!enumInfo || bitCount >= 64 || !(rawValue & (uint64_t{ 1 } << (bitCount - 1))))
			return unsignedValue;

		const auto signedValue = static_cast<int64_t>(rawValue | ~((uint64_t{ 1 } << bitCount) - 1));

		if (hasEnumValue(*enumInfo, signedValue) && !hasEnumValue(*enumInfo, unsignedValue))
			return signedValue;

		return unsignedValue;
	}

	std::string readUtf16(const uint64_t address, const int length)
	{
		if (!address || length <= 0)
			return {};

		std::vector<std::byte> text(static_cast<size_t>(length) * sizeof(char16_t));
		Memory::read(reinterpret_cast<const void*>(address), text.data(), text.size());

		return Reflection::decodeUtf16(text);
	}
}

Reflection::FieldValue::FieldValue(SnapshotStorage storage, EngineStructs::Member info, const size_t storageOffset, const uint64_t address, const StructLayoutMode layoutMode)
    : storage(std::move(storage)), info(std::move(info)), storageOffset(storageOffset), address(address), layoutMode(layoutMode)
{
}

bool Reflection::FieldValue::isValid() const
{
	if (!storage || info.size <= 0)
		return false;

	const auto fieldSize = static_cast<size_t>(getSize());

	return storageOffset <= storage->size() && fieldSize <= storage->size() - storageOffset;
}

int Reflection::FieldValue::getSize() const
{
	return memberStorageSize(info);
}

std::span<const std::byte> Reflection::FieldValue::getBytes() const
{
	if (!isValid())
		return {};

	return { storage->data() + storageOffset, static_cast<size_t>(getSize()) };
}

bool Reflection::FieldValue::isStruct() const
{
	return !info.missed && info.type.propertyType == PropertyType::StructProperty && findStruct(info.type.name) != nullptr;
}

bool Reflection::FieldValue::isEnum() const
{
	return !info.missed && !info.isBit && findEnum(enumNameOf(info.type)) != nullptr;
}

Reflection::StructValue Reflection::FieldValue::asStruct() const
{
	if (!isValid() || !isStruct())
		return {};

	const auto structInfo = findStruct(info.type.name);
	if (structSize(structInfo) <= 0 || structSize(structInfo) > getSize())
		return {};

	return { storage, structInfo, storageOffset, address, layoutMode };
}

Reflection::StructArrayView Reflection::FieldValue::asStructArray() const
{
	if (!isValid())
		return {};

	return StructArrayView::create(address, info.type, layoutMode);
}

Reflection::EnumValue Reflection::FieldValue::asEnum() const
{
	if (!isValid() || !isEnum())
		return {};

	const auto elementSize = memberElementSize(info);
	if (elementSize <= 0 || elementSize > static_cast<int>(sizeof(uint64_t)) || elementSize > getSize())
		return {};

	uint64_t rawValue = 0;
	std::memcpy(&rawValue, storage->data() + storageOffset, elementSize);

	return { enumNameOf(info.type), rawValue, elementSize, address };
}

std::string Reflection::FieldValue::asString() const
{
	if (!isValid())
		return {};

	if (info.type.propertyType == PropertyType::NameProperty)
	{
		const auto nameBytes = getBytes();
		if (nameBytes.size() < static_cast<size_t>(UnrealLayout::nameSize()))
			return {};

		return EngineCore::FNameToString(UnrealLayout::decodeName(reinterpret_cast<const uint8_t*>(nameBytes.data())));
	}

	if (info.type.name == "FText")
		return readFText(address);

	if (info.type.name != "FString")
		return {};

	const auto header = parseArrayHeader(getBytes());
	if (!header)
		return {};

	return readUtf16(header->data, std::min(header->count, maxStringLength));
}

Reflection::WeakObjectReference Reflection::FieldValue::asWeakObject() const
{
	return as<WeakObjectReference>();
}

Reflection::FieldValue Reflection::FieldValue::getAt(const size_t index) const
{
	return asStruct().getAt(index);
}

Reflection::FieldValue Reflection::FieldValue::get(const std::string& memberName) const
{
	return asStruct().get(memberName);
}

Reflection::StructArrayView Reflection::StructArrayView::create(const uint64_t arrayAddress, const fieldType& arrayType, const StructLayoutMode layoutMode)
{
	if (arrayType.propertyType != PropertyType::ArrayProperty || arrayType.subTypes.size() != 1)
		return {};

	const auto& elementType = arrayType.subTypes[0];
	if (elementType.propertyType != PropertyType::StructProperty)
		return {};

	const auto elementInfo = findStruct(elementType.name);
	const auto elementSize = typeSize(elementType);

	if (!elementInfo || elementSize <= 0)
		return {};

	const auto header = readArrayHeader(arrayAddress);
	if (!header)
		return {};

	return { *header, elementSize, elementInfo, layoutMode };
}

Reflection::StructArrayView::StructArrayView(const ArrayHeader& header, const int elementSize, const EngineStructs::Struct* elementInfo, const StructLayoutMode layoutMode)
    : header(header), elementSize(elementSize), elementInfo(elementInfo), layoutMode(layoutMode)
{
}

bool Reflection::StructArrayView::isValid() const
{
	return header.data != 0 && header.count > 0 && header.capacity >= header.count && elementSize > 0 && elementInfo;
}

bool Reflection::StructArrayView::isValidIndex(const int32_t index) const
{
	return isValid() && index >= 0 && index < header.count;
}

Reflection::StructValue Reflection::StructArrayView::get(const int32_t index) const
{
	if (!isValidIndex(index))
		return {};

	const auto elementAddress = header.data + static_cast<uint64_t>(index) * elementSize;

	return readStruct(elementAddress, elementInfo, layoutMode);
}

std::vector<Reflection::StructValue> Reflection::StructArrayView::readAll() const
{
	std::vector<StructValue> values;

	if (!isValid())
		return values;

	values.reserve(header.count);

	for (int32_t index = 0; index < header.count; index++)
	{
		if (auto value = get(index))
			values.push_back(std::move(value));
	}

	return values;
}

void Reflection::StructArrayView::forEach(const std::function<void(const StructValue&, int32_t)>& callback) const
{
	if (!callback || !isValid())
		return;

	for (int32_t index = 0; index < header.count; index++)
	{
		if (const auto value = get(index))
			callback(value, index);
	}
}

Reflection::StructValue::StructValue(SnapshotStorage storage, const EngineStructs::Struct* info, const size_t storageOffset, const uint64_t address, const StructLayoutMode layoutMode)
    : storage(std::move(storage)), info(info), storageOffset(storageOffset), address(address), layoutMode(layoutMode)
{
}

bool Reflection::StructValue::isValid() const
{
	const auto size = static_cast<size_t>(structSize(info));

	return storage && size > 0 && storageOffset <= storage->size() && size <= storage->size() - storageOffset;
}

int Reflection::StructValue::getSize() const
{
	return isValid() ? structSize(info) : 0;
}

std::span<const std::byte> Reflection::StructValue::getBytes() const
{
	if (!isValid())
		return {};

	return { storage->data() + storageOffset, static_cast<size_t>(getSize()) };
}

std::vector<EngineStructs::Member> Reflection::StructValue::getFields() const
{
	if (!isValid())
		return {};

	return buildStructLayout(info, layoutMode);
}

size_t Reflection::StructValue::getFieldCount() const
{
	return getFields().size();
}

size_t Reflection::StructValue::getReflectedFieldCount() const
{
	if (!isValid())
		return 0;

	return buildStructLayout(info, StructLayoutMode::ReflectedFields).size();
}

Reflection::FieldValue Reflection::StructValue::makeField(EngineStructs::Member member) const
{
	const auto size = getSize();
	if (member.offset < 0 || member.offset >= size)
		return {};

	auto fieldEnd = size;

	for (const auto& candidate : buildStructLayout(info, StructLayoutMode::ReflectedFields))
	{
		if (candidate.offset > member.offset)
			fieldEnd = std::min(fieldEnd, candidate.offset);
	}

	const auto availableSize = fieldEnd - member.offset;
	const auto reflectedSize = memberStorageSize(member);

	if (availableSize <= 0 || reflectedSize <= 0)
		return {};

	if (reflectedSize > availableSize)
	{
		member.size = availableSize;
		member.arrayDim = 1;
	}

	const auto fieldOffset = static_cast<size_t>(member.offset);

	return { storage, std::move(member), storageOffset + fieldOffset, address + fieldOffset, layoutMode };
}

Reflection::FieldValue Reflection::StructValue::getAt(const size_t index) const
{
	if (!isValid())
		return {};

	auto fields = getFields();
	if (index >= fields.size())
		return {};

	return makeField(std::move(fields[index]));
}

Reflection::FieldValue Reflection::StructValue::get(const std::string& memberName) const
{
	if (!isValid())
		return {};

	auto fields = getFields();

	const auto field = std::ranges::find(fields, memberName, &EngineStructs::Member::name);
	if (field == fields.end())
		return {};

	return makeField(std::move(*field));
}

Reflection::EnumValue::EnumValue(std::string enumName, const uint64_t rawValue, const int size, const uint64_t address)
    : enumName(std::move(enumName)), size(size), address(address)
{
	value = decodeEnumValue(findEnum(this->enumName), rawValue, size);
}

const EngineStructs::Enum* Reflection::EnumValue::getInfo() const
{
	return isValid() ? findEnum(enumName) : nullptr;
}

std::string Reflection::EnumValue::getName() const
{
	const auto enumInfo = getInfo();
	if (!enumInfo)
		return {};

	const auto entry = std::ranges::find_if(enumInfo->members,
	                                        [this](const std::pair<std::string, int>& member)
	                                        {
		                                        return member.second == value;
	                                        });

	return entry != enumInfo->members.end() ? entry->first : std::string();
}

std::string Reflection::EnumValue::toString() const
{
	if (!isValid())
		return {};

	if (auto name = getName(); !name.empty())
		return name;

	return enumName + "(" + std::to_string(value) + ")";
}

Reflection::StructValue Reflection::readStruct(const uint64_t structAddress, const EngineStructs::Struct* struc, const StructLayoutMode layoutMode)
{
	const auto size = structSize(struc);
	if (!structAddress || size <= 0)
		return {};

	auto bytes = std::make_shared<std::vector<std::byte>>(size);
	Memory::read(reinterpret_cast<const void*>(structAddress), bytes->data(), bytes->size());

	return { std::move(bytes), struc, 0, structAddress, layoutMode };
}

Reflection::StructValue Reflection::readStruct(const uint64_t structAddress, const std::string& structName, const StructLayoutMode layoutMode)
{
	return readStruct(structAddress, findStruct(structName), layoutMode);
}

Reflection::StructValue Reflection::readStructProperty(const uint64_t objectAddress, const std::string& className, const std::string& memberName, const StructLayoutMode layoutMode)
{
	const auto member = findMember(findStruct(className), memberName);
	if (!objectAddress || !member || member->type.propertyType != PropertyType::StructProperty)
		return {};

	return readStruct(objectAddress + member->offset, findStruct(member->type.name), layoutMode);
}

Reflection::StructArrayView Reflection::readStructArrayProperty(const uint64_t objectAddress, const std::string& className, const std::string& memberName, const StructLayoutMode layoutMode)
{
	const auto member = findMember(findStruct(className), memberName);
	if (!objectAddress || !member)
		return {};

	return StructArrayView::create(objectAddress + member->offset, member->type, layoutMode);
}

Reflection::EnumValue Reflection::readEnum(const uint64_t enumAddress, const std::string& enumName, int size)
{
	if (size <= 0)
	{
		const auto enumInfo = findEnum(enumName);
		size = enumInfo ? enumInfo->size : 0;
	}

	if (!enumAddress || size <= 0 || size > static_cast<int>(sizeof(uint64_t)))
		return {};

	uint64_t rawValue = 0;
	Memory::read(reinterpret_cast<const void*>(enumAddress), &rawValue, size);

	return { enumName, rawValue, size, enumAddress };
}

Reflection::EnumValue Reflection::readEnumProperty(const uint64_t objectAddress, const std::string& className, const std::string& memberName)
{
	const auto member = findMember(findStruct(className), memberName);
	if (!objectAddress || !member)
		return {};

	const auto enumName = enumNameOf(member->type);
	if (enumName.empty())
		return {};

	return readEnum(objectAddress + member->offset, enumName, memberElementSize(*member));
}

std::string Reflection::enumNameOf(const fieldType& type)
{
	if (type.propertyType == PropertyType::EnumProperty)
		return type.name;

	if (type.propertyType == PropertyType::ByteProperty && type.subTypes.size() == 1)
		return type.subTypes[0].name;

	return {};
}

Reflection::TextLayout Reflection::textLayout()
{
	TextLayout layout;

	if (const auto dataMember = findMember(findStruct("FText"), "Data"))
		layout.dataOffset = dataMember->offset;

	const auto textData = findStruct("FTextData");

	if (const auto textMember = findMember(textData, "Name"))
		layout.textOffset = textMember->offset;

	if (const auto lengthMember = findMember(textData, "Length"))
		layout.lengthOffset = lengthMember->offset;

	return layout;
}

std::string Reflection::readFString(const uint64_t address, const int maxLength)
{
	const auto header = readArrayHeader(address);
	if (!header)
		return {};

	return readUtf16(header->data, std::min(header->count, maxLength));
}

std::string Reflection::readFText(const uint64_t address, const int maxLength)
{
	if (!address)
		return {};

	const auto layout = textLayout();

	const auto textData = Memory::read<uint64_t>(address + layout.dataOffset);
	if (!textData)
		return {};

	const auto text = Memory::read<uint64_t>(textData + layout.textOffset);
	const auto length = Memory::read<int32_t>(textData + layout.lengthOffset);

	return readUtf16(text, std::clamp(length, 0, maxLength));
}

std::string Reflection::readFName(const uint64_t address)
{
	if (!address)
		return {};

	return EngineCore::FNameToString(UnrealLayout::readName(address));
}

Reflection::WeakObjectReference Reflection::readWeakObject(const uint64_t address)
{
	if (!address)
		return {};

	return Memory::read<WeakObjectReference>(address);
}
