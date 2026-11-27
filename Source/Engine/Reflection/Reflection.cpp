#include "Engine/Reflection/Reflection.hpp"

#include "Common/Platform.hpp"
#include "Config/Datatypes.hpp"
#include "Engine/Core/EngineCore.hpp"
#include "Engine/Reflection/Containers.hpp"
#include "Engine/Unreal/UnrealLayout.hpp"

#include <algorithm>
#include <limits>

int Reflection::resolveAlignment(const AlignmentRule rule, const int elementSize)
{
	switch (rule)
	{
	case AlignmentRule::Four: return 4;
	case AlignmentRule::Eight: return 8;
	case AlignmentRule::ElementSize: return elementSize == 1 || elementSize == 2 || elementSize == 4 || elementSize == 8 ? elementSize : 0;
	default: return 0;
	}
}

Reflection::AlignmentRule Reflection::alignmentRule(const PropertyType propertyType)
{
	switch (propertyType)
	{
	case PropertyType::BoolProperty:
	case PropertyType::ByteProperty:
	case PropertyType::EnumProperty:
	case PropertyType::Int8Property:
	case PropertyType::Int16Property:
	case PropertyType::IntProperty:
	case PropertyType::Int64Property:
	case PropertyType::UInt16Property:
	case PropertyType::UInt32Property:
	case PropertyType::UInt64Property:
	case PropertyType::FloatProperty:
	case PropertyType::DoubleProperty: return AlignmentRule::ElementSize;

	case PropertyType::NameProperty:
	case PropertyType::WeakObjectProperty: return AlignmentRule::Four;

	case PropertyType::StrProperty:
	case PropertyType::TextProperty:
	case PropertyType::ArrayProperty:
	case PropertyType::SetProperty:
	case PropertyType::MapProperty:
	case PropertyType::ObjectProperty:
	case PropertyType::ClassProperty:
	case PropertyType::InterfaceProperty: return AlignmentRule::Eight;

	default: return AlignmentRule::Unknown;
	}
}

EngineStructs::Struct* Reflection::findStruct(const std::string& cppName)
{
	const auto info = EngineCore::getInfoOfObject(cppName);
	if (!info || !info->valid || (info->type != ObjectInfo::OI_Struct && info->type != ObjectInfo::OI_Class))
		return nullptr;

	return static_cast<EngineStructs::Struct*>(info->target);
}

EngineStructs::Enum* Reflection::findEnum(const std::string& cppName)
{
	const auto info = EngineCore::getInfoOfObject(cppName);
	if (!info || !info->valid || info->type != ObjectInfo::OI_Enum)
		return nullptr;

	return static_cast<EngineStructs::Enum*>(info->target);
}

int Reflection::typeSize(const fieldType& type)
{
	if (type.size > 0)
		return type.size;

	if (type.propertyType == PropertyType::ObjectProperty || type.propertyType == PropertyType::ClassProperty)
		return sizeof(uint64_t);

	if (const auto basicSize = getSize(type.name); basicSize > 0)
		return basicSize;

	switch (type.propertyType)
	{
	case PropertyType::ArrayProperty:
	case PropertyType::StrProperty: return arrayHeaderSize;

	case PropertyType::TextProperty: return type.name == "FString" ? arrayHeaderSize : sizeof(FText);

	case PropertyType::MapProperty:
	case PropertyType::SetProperty: return sparseContainerSize;

	case PropertyType::WeakObjectProperty: return sizeof(FWeakObjectPtr);

	case PropertyType::NameProperty: return UnrealLayout::nameSize();

	case PropertyType::ByteProperty: return sizeof(uint8_t);

	case PropertyType::EnumProperty:
	{
		const auto enumInfo = findEnum(type.name);
		return enumInfo ? enumInfo->size : 0;
	}

	default: break;
	}

	if (const auto structInfo = findStruct(type.name))
		return structInfo->maxSize > 0 ? structInfo->maxSize : structInfo->size;

	return 0;
}

int Reflection::typeAlignment(const fieldType& type)
{
	if (type.alignment > 0)
		return type.alignment;

	if (type.propertyType == PropertyType::StructProperty)
	{
		const auto structInfo = findStruct(type.name);
		return structInfo ? structInfo->minAlignment : 0;
	}

	return resolveAlignment(alignmentRule(type.propertyType), typeSize(type));
}

int Reflection::memberElementSize(const EngineStructs::Member& member)
{
	if (member.arrayDim > 1 && member.size > 0)
		return member.size / member.arrayDim;

	return member.size > 0 ? member.size : typeSize(member.type);
}

int Reflection::memberStorageSize(const EngineStructs::Member& member)
{
	return memberElementSize(member) * std::max(member.arrayDim, 1);
}

const EngineStructs::Member* Reflection::findMember(const EngineStructs::Struct* struc, const std::string& memberName)
{
	if (!struc)
		return nullptr;

	const auto findIn = [&memberName](const EngineStructs::Struct* owner) -> const EngineStructs::Member*
	{
		const auto member = std::ranges::find(owner->definedMembers, memberName, &EngineStructs::Member::name);
		return member != owner->definedMembers.end() ? &*member : nullptr;
	};

	if (const auto member = findIn(struc))
		return member;

	for (const auto super : struc->supers)
	{
		if (const auto member = super ? findIn(super) : nullptr)
			return member;
	}

	return nullptr;
}

int Reflection::getMemberOffset(const std::string& structName, const std::string& memberName)
{
	const auto member = findMember(findStruct(structName), memberName);
	return member ? member->offset : -1;
}

std::vector<EngineStructs::Member> Reflection::buildStructLayout(const EngineStructs::Struct* struc, const StructLayoutMode layoutMode)
{
	if (!struc)
		return {};

	std::vector<EngineStructs::Member> reflected;

	const auto collect = [&reflected](const EngineStructs::Struct* owner)
	{
		for (const auto& member : owner->definedMembers)
		{
			if (!member.missed)
				reflected.push_back(member);
		}
	};

	for (const auto super : struc->supers)
	{
		if (super)
			collect(super);
	}

	collect(struc);

	std::ranges::stable_sort(reflected, {}, &EngineStructs::Member::offset);

	const auto duplicates = std::ranges::unique(reflected,
	                                            [](const EngineStructs::Member& first, const EngineStructs::Member& second)
	                                            {
		                                            return first.name == second.name && first.type.name == second.type.name && first.offset == second.offset &&
													       first.size == second.size && first.bitOffset == second.bitOffset;
	                                            });

	reflected.erase(duplicates.begin(), duplicates.end());

	if (layoutMode == StructLayoutMode::ReflectedFields)
		return reflected;

	std::vector<EngineStructs::Member> layout;
	layout.reserve(reflected.size() * 2 + 1);

	int cursor = 0;

	const auto padTo = [&](const int offset)
	{
		if (offset <= cursor)
			return;

		EngineStructs::Member padding;
		padding.missed = true;
		padding.type = { false, PropertyType::BoolProperty, TYPE_UCHAR };
		padding.offset = cursor;
		padding.size = offset - cursor;

		char paddingName[48];
		Platform::formatTo(paddingName, "UnknownData_0x%X[0x%X]", padding.offset, padding.size);
		padding.name = paddingName;

		layout.push_back(padding);
	};

	for (const auto& member : reflected)
	{
		padTo(member.offset);

		layout.push_back(member);

		const auto storageSize = memberStorageSize(member);
		if (member.offset <= std::numeric_limits<int>::max() - storageSize)
			cursor = std::max(cursor, member.offset + storageSize);
	}

	padTo(struc->maxSize > 0 ? struc->maxSize : struc->size);

	return layout;
}
