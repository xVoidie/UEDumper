#include "Core/Live/Values.hpp"

#include "Core/Engine/Engine.hpp"

#include <algorithm>

namespace
{
	int StructSize(const Reflection::Struct* structure)
	{
		if (!structure)
			return 0;

		return structure->maxSize > 0 ? structure->maxSize : structure->size;
	}

	bool HasEnumValue(const Reflection::Enum& enumInfo, const int64_t value)
	{
		return std::ranges::any_of(enumInfo.members,
		                           [value](const std::pair<std::string, int64_t>& entry)
		                           {
			                           return entry.second == value;
		                           });
	}

	int64_t DecodeEnumValue(const Reflection::Enum* enumInfo, const uint64_t rawValue, const int size)
	{
		const auto bitCount = size * 8;
		const auto unsignedValue = static_cast<int64_t>(rawValue);

		if (!enumInfo || bitCount >= 64 || !(rawValue & (uint64_t{ 1 } << (bitCount - 1))))
			return unsignedValue;

		const auto signedValue = static_cast<int64_t>(rawValue | ~((uint64_t{ 1 } << bitCount) - 1));

		if (HasEnumValue(*enumInfo, signedValue) && !HasEnumValue(*enumInfo, unsignedValue))
			return signedValue;

		return unsignedValue;
	}
}

Live::FieldValue::FieldValue(const ValueReader* reader, SnapshotStorage storage, Reflection::Member info, const size_t storageOffset, const uint64_t address,
                             const StructLayoutMode layoutMode)
    : reader(reader), storage(std::move(storage)), info(std::move(info)), storageOffset(storageOffset), address(address), layoutMode(layoutMode)
{
}

bool Live::FieldValue::IsValid() const
{
	if (!reader || !storage || info.size <= 0)
		return false;

	const auto fieldSize = static_cast<size_t>(GetSize());

	return storageOffset <= storage->size() && fieldSize <= storage->size() - storageOffset;
}

int Live::FieldValue::GetSize() const
{
	return reader ? reader->GetLayout().MemberStorageSize(info) : 0;
}

std::span<const std::byte> Live::FieldValue::GetBytes() const
{
	if (!IsValid())
		return {};

	return { storage->data() + storageOffset, static_cast<size_t>(GetSize()) };
}

bool Live::FieldValue::IsStruct() const
{
	return reader && !info.missed && info.type.kind == PropertyKind::StructProperty && reader->GetLayout().FindStruct(info.type.name) != nullptr;
}

bool Live::FieldValue::IsEnum() const
{
	return reader && !info.missed && !info.isBit && reader->GetLayout().FindEnum(EnumNameOf(info.type)) != nullptr;
}

Live::StructValue Live::FieldValue::AsStruct() const
{
	if (!IsValid() || !IsStruct())
		return {};

	const auto structInfo = reader->GetLayout().FindStruct(info.type.name);
	if (StructSize(structInfo) <= 0 || StructSize(structInfo) > GetSize())
		return {};

	return { reader, storage, structInfo, storageOffset, address, layoutMode };
}

Live::StructArrayView Live::FieldValue::AsStructArray() const
{
	if (!IsValid())
		return {};

	return StructArrayView::Create(*reader, address, info.type, layoutMode);
}

Live::EnumValue Live::FieldValue::AsEnum() const
{
	if (!IsValid() || !IsEnum())
		return {};

	const auto elementSize = reader->GetLayout().MemberElementSize(info);
	if (elementSize <= 0 || elementSize > static_cast<int>(sizeof(uint64_t)) || elementSize > GetSize())
		return {};

	uint64_t rawValue = 0;
	std::memcpy(&rawValue, storage->data() + storageOffset, static_cast<size_t>(elementSize));

	return { *reader, EnumNameOf(info.type), rawValue, elementSize, address };
}

std::string Live::FieldValue::AsString() const
{
	if (!IsValid())
		return {};

	if (info.type.kind == PropertyKind::NameProperty)
		return reader->DecodeFName(GetBytes(), address);

	if (info.type.name == "FText")
		return reader->ReadFText(address);

	if (info.type.name != "FString")
		return {};

	const auto header = ParseArrayHeader(GetBytes());
	if (!header)
		return {};

	return reader->ReadUtf16(header->data, std::min(header->count, maxStringLength));
}

Live::WeakObjectReference Live::FieldValue::AsWeakObject() const
{
	return As<WeakObjectReference>();
}

Live::FieldValue Live::FieldValue::GetAt(const size_t index) const
{
	return AsStruct().GetAt(index);
}

Live::FieldValue Live::FieldValue::Get(const std::string& memberName) const
{
	return AsStruct().Get(memberName);
}

Live::StructArrayView Live::StructArrayView::Create(const ValueReader& reader, const uint64_t arrayAddress, const Reflection::FieldType& arrayType, const StructLayoutMode layoutMode)
{
	if (arrayType.kind != PropertyKind::ArrayProperty || arrayType.subTypes.size() != 1)
		return {};

	const auto& elementType = arrayType.subTypes[0];
	if (elementType.kind != PropertyKind::StructProperty)
		return {};

	const auto elementInfo = reader.GetLayout().FindStruct(elementType.name);
	const auto elementSize = reader.GetLayout().TypeSize(elementType);

	if (!elementInfo || elementSize <= 0)
		return {};

	const auto header = ReadArrayHeader(reader.GetProcess(), arrayAddress);
	if (!header)
		return {};

	return { &reader, *header, elementSize, elementInfo, layoutMode };
}

Live::StructArrayView::StructArrayView(const ValueReader* reader, const ArrayHeader& header, const int elementSize, const Reflection::Struct* elementInfo,
                                       const StructLayoutMode layoutMode)
    : reader(reader), header(header), elementSize(elementSize), elementInfo(elementInfo), layoutMode(layoutMode)
{
}

bool Live::StructArrayView::IsValid() const
{
	return reader && header.data != 0 && header.count > 0 && header.capacity >= header.count && elementSize > 0 && elementInfo;
}

bool Live::StructArrayView::IsValidIndex(const int32_t index) const
{
	return IsValid() && index >= 0 && index < header.count;
}

Live::StructValue Live::StructArrayView::Get(const int32_t index) const
{
	if (!IsValidIndex(index))
		return {};

	const auto elementAddress = header.data + static_cast<uint64_t>(index) * static_cast<uint64_t>(elementSize);

	return reader->ReadStruct(elementAddress, elementInfo, layoutMode);
}

std::vector<Live::StructValue> Live::StructArrayView::ReadAll() const
{
	std::vector<StructValue> values;

	if (!IsValid())
		return values;

	values.reserve(static_cast<size_t>(header.count));

	for (int32_t index = 0; index < header.count; index++)
	{
		if (auto value = Get(index))
			values.push_back(std::move(value));
	}

	return values;
}

void Live::StructArrayView::ForEach(const std::function<void(const StructValue&, int32_t)>& callback) const
{
	if (!callback || !IsValid())
		return;

	for (int32_t index = 0; index < header.count; index++)
	{
		if (const auto value = Get(index))
			callback(value, index);
	}
}

Live::StructValue::StructValue(const ValueReader* reader, SnapshotStorage storage, const Reflection::Struct* info, const size_t storageOffset, const uint64_t address,
                               const StructLayoutMode layoutMode)
    : reader(reader), storage(std::move(storage)), info(info), storageOffset(storageOffset), address(address), layoutMode(layoutMode)
{
}

bool Live::StructValue::IsValid() const
{
	const auto size = static_cast<size_t>(StructSize(info));

	return reader && storage && size > 0 && storageOffset <= storage->size() && size <= storage->size() - storageOffset;
}

int Live::StructValue::GetSize() const
{
	return IsValid() ? StructSize(info) : 0;
}

std::span<const std::byte> Live::StructValue::GetBytes() const
{
	if (!IsValid())
		return {};

	return { storage->data() + storageOffset, static_cast<size_t>(GetSize()) };
}

std::vector<Reflection::Member> Live::StructValue::GetFields() const
{
	if (!IsValid())
		return {};

	return reader->GetLayout().BuildStructLayout(info, layoutMode);
}

size_t Live::StructValue::GetFieldCount() const
{
	return GetFields().size();
}

size_t Live::StructValue::GetReflectedFieldCount() const
{
	if (!IsValid())
		return 0;

	return reader->GetLayout().BuildStructLayout(info, StructLayoutMode::ReflectedFields).size();
}

Live::FieldValue Live::StructValue::MakeField(Reflection::Member member) const
{
	const auto size = GetSize();
	if (member.offset < 0 || member.offset >= size)
		return {};

	auto fieldEnd = size;

	for (const auto& candidate : reader->GetLayout().BuildStructLayout(info, StructLayoutMode::ReflectedFields))
	{
		if (candidate.offset > member.offset)
			fieldEnd = std::min(fieldEnd, candidate.offset);
	}

	const auto availableSize = fieldEnd - member.offset;
	const auto reflectedSize = reader->GetLayout().MemberStorageSize(member);

	if (availableSize <= 0 || reflectedSize <= 0)
		return {};

	if (reflectedSize > availableSize)
	{
		member.size = availableSize;
		member.arrayDim = 1;
	}

	const auto fieldOffset = static_cast<size_t>(member.offset);

	return { reader, storage, std::move(member), storageOffset + fieldOffset, address + fieldOffset, layoutMode };
}

Live::FieldValue Live::StructValue::GetAt(const size_t index) const
{
	if (!IsValid())
		return {};

	auto fields = GetFields();
	if (index >= fields.size())
		return {};

	return MakeField(std::move(fields[index]));
}

Live::FieldValue Live::StructValue::Get(const std::string& memberName) const
{
	if (!IsValid())
		return {};

	auto fields = GetFields();

	const auto field = std::ranges::find(fields, memberName, &Reflection::Member::name);
	if (field == fields.end())
		return {};

	return MakeField(std::move(*field));
}

Live::EnumValue::EnumValue(const ValueReader& reader, std::string enumName, const uint64_t rawValue, const int size, const uint64_t address)
    : reader(&reader), enumName(std::move(enumName)), size(size), address(address)
{
	value = DecodeEnumValue(reader.GetLayout().FindEnum(this->enumName), rawValue, size);
}

const Reflection::Enum* Live::EnumValue::GetInfo() const
{
	return IsValid() && reader ? reader->GetLayout().FindEnum(enumName) : nullptr;
}

std::string Live::EnumValue::GetName() const
{
	const auto enumInfo = GetInfo();
	if (!enumInfo)
		return {};

	const auto entry = std::ranges::find_if(enumInfo->members,
	                                        [this](const std::pair<std::string, int64_t>& member)
	                                        {
		                                        return member.second == value;
	                                        });

	return entry != enumInfo->members.end() ? entry->first : std::string();
}

std::string Live::EnumValue::ToString() const
{
	if (!IsValid())
		return {};

	if (auto name = GetName(); !name.empty())
		return name;

	return enumName + "(" + std::to_string(value) + ")";
}

std::string Live::EnumNameOf(const Reflection::FieldType& type)
{
	if (type.kind == PropertyKind::EnumProperty)
		return type.name;

	if (type.kind == PropertyKind::ByteProperty && type.subTypes.size() == 1)
		return type.subTypes[0].name;

	return {};
}

Live::ValueReader::ValueReader(Engine& engine, const Reflection::Database& database) : engine(engine), layout(database, engine.Offsets().name.record.size)
{
}

const Process& Live::ValueReader::GetProcess() const
{
	return engine.GetProcess();
}

Live::StructValue Live::ValueReader::ReadStruct(const uint64_t structAddress, const Reflection::Struct* structure, const StructLayoutMode layoutMode) const
{
	const auto size = StructSize(structure);
	if (!structAddress || size <= 0)
		return {};

	auto bytes = std::make_shared<std::vector<std::byte>>(static_cast<size_t>(size));
	GetProcess().Read(structAddress, bytes->data(), bytes->size());

	return { this, std::move(bytes), structure, 0, structAddress, layoutMode };
}

Live::StructValue Live::ValueReader::ReadStruct(const uint64_t structAddress, const std::string& structName, const StructLayoutMode layoutMode) const
{
	return ReadStruct(structAddress, layout.FindStruct(structName), layoutMode);
}

Live::StructValue Live::ValueReader::ReadStructProperty(const uint64_t objectAddress, const std::string& className, const std::string& memberName,
                                                        const StructLayoutMode layoutMode) const
{
	const auto member = Layout::FindMember(layout.FindStruct(className), memberName);
	if (!objectAddress || !member || member->type.kind != PropertyKind::StructProperty)
		return {};

	return ReadStruct(objectAddress + static_cast<uint64_t>(member->offset), layout.FindStruct(member->type.name), layoutMode);
}

Live::StructArrayView Live::ValueReader::ReadStructArrayProperty(const uint64_t objectAddress, const std::string& className, const std::string& memberName,
                                                                 const StructLayoutMode layoutMode) const
{
	const auto member = Layout::FindMember(layout.FindStruct(className), memberName);
	if (!objectAddress || !member)
		return {};

	return StructArrayView::Create(*this, objectAddress + static_cast<uint64_t>(member->offset), member->type, layoutMode);
}

Live::EnumValue Live::ValueReader::ReadEnum(const uint64_t enumAddress, const std::string& enumName, int size) const
{
	if (size <= 0)
	{
		const auto enumInfo = layout.FindEnum(enumName);
		size = enumInfo ? enumInfo->size : 0;
	}

	if (!enumAddress || size <= 0 || size > static_cast<int>(sizeof(uint64_t)))
		return {};

	uint64_t rawValue = 0;
	GetProcess().Read(enumAddress, &rawValue, static_cast<size_t>(size));

	return { *this, enumName, rawValue, size, enumAddress };
}

Live::EnumValue Live::ValueReader::ReadEnumProperty(const uint64_t objectAddress, const std::string& className, const std::string& memberName) const
{
	const auto member = Layout::FindMember(layout.FindStruct(className), memberName);
	if (!objectAddress || !member)
		return {};

	const auto enumName = EnumNameOf(member->type);
	if (enumName.empty())
		return {};

	return ReadEnum(objectAddress + static_cast<uint64_t>(member->offset), enumName, layout.MemberElementSize(*member));
}

Live::TextLayout Live::ValueReader::GetTextLayout() const
{
	TextLayout textLayout;

	if (const auto dataMember = Layout::FindMember(layout.FindStruct("FText"), "Data"))
		textLayout.dataOffset = dataMember->offset;

	const auto textData = layout.FindStruct("FTextData");

	if (const auto textMember = Layout::FindMember(textData, "Name"))
		textLayout.textOffset = textMember->offset;

	if (const auto lengthMember = Layout::FindMember(textData, "Length"))
		textLayout.lengthOffset = lengthMember->offset;

	return textLayout;
}

std::string Live::ValueReader::ReadFString(const uint64_t address, const int maxLength) const
{
	const auto header = ReadArrayHeader(GetProcess(), address);
	if (!header)
		return {};

	return ReadUtf16(header->data, std::min(header->count, maxLength));
}

std::string Live::ValueReader::ReadFText(const uint64_t address, const int maxLength) const
{
	if (!address)
		return {};

	const auto textLayout = GetTextLayout();
	const auto& process = GetProcess();

	const auto textData = process.Read<uint64_t>(address + static_cast<uint64_t>(textLayout.dataOffset));
	if (!textData)
		return {};

	const auto text = process.Read<uint64_t>(textData + static_cast<uint64_t>(textLayout.textOffset));
	const auto length = process.Read<int32_t>(textData + static_cast<uint64_t>(textLayout.lengthOffset));

	return ReadUtf16(text, std::clamp(length, 0, maxLength));
}

std::string Live::ValueReader::ReadFName(const uint64_t address) const
{
	if (!address)
		return {};

	return engine.Names().ToString(engine.ReadName(address));
}

std::string Live::ValueReader::DecodeFName(const std::span<const std::byte> nameBytes, const uint64_t address) const
{
	if (nameBytes.size() < static_cast<size_t>(layout.NameSize()))
		return {};

	return engine.Names().ToString(engine.DecodeName(reinterpret_cast<const uint8_t*>(nameBytes.data()), address));
}

Live::WeakObjectReference Live::ValueReader::ReadWeakObject(const uint64_t address) const
{
	if (!address)
		return {};

	return GetProcess().Read<WeakObjectReference>(address);
}

std::string Live::ValueReader::ReadUtf16(const uint64_t address, const int length) const
{
	if (!address || length <= 0)
		return {};

	std::vector<std::byte> text(static_cast<size_t>(length) * sizeof(char16_t));
	GetProcess().Read(address, text.data(), text.size());

	return DecodeUtf16(text);
}
