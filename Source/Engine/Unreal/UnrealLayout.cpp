#include "Engine/Unreal/UnrealLayout.hpp"

#include "Common/Logger.hpp"
#include "Engine/Unreal/UnrealClasses.hpp"
#include "Memory/Memory.hpp"
#include "Settings/EngineSettings.hpp"

#include <array>

namespace
{
	UnrealLayout::GameLayouts currentLayouts = UnrealLayout::computeLayouts({});

	UnrealLayout::Abi currentAbi = UnrealLayout::Abi::Msvc;

	template <typename Class, typename Member>
	int localOffset(Member Class::* member)
	{
		static const Class instance{};

		return static_cast<int>(reinterpret_cast<const char*>(&(instance.*member)) - reinterpret_cast<const char*>(&instance));
	}

	template <typename Class, typename Member>
	UnrealLayout::FieldMapping field(Member Class::* member, const int gameOffset, const int gameSize = sizeof(Member))
	{
		return { localOffset(member), gameOffset, std::min(gameSize, static_cast<int>(sizeof(Member))), false };
	}

	template <typename Class>
	UnrealLayout::FieldMapping name(FName Class::* member, const int gameOffset)
	{
		return { localOffset(member), gameOffset, static_cast<int>(sizeof(FName)), true };
	}

	template <typename Class>
	void assign(const UnrealLayout::ClassLayout* base, const UnrealLayout::RecordSize& game, std::vector<UnrealLayout::FieldMapping> fields)
	{
		Class::layout = { base, game, static_cast<int>(sizeof(Class)), std::move(fields) };
	}
}

UnrealLayout::Settings UnrealLayout::currentSettings()
{
	Settings settings;
	settings.version = EngineSettings::_UE_VERSION;
	settings.casePreservingName = EngineSettings::_WITH_CASE_PRESERVING_NAME != 0;
	settings.outlineNumber = EngineSettings::_UE_FNAME_OUTLINE_NUMBER != 0;
	settings.fastIsChildOf = EngineSettings::_USTRUCT_FAST_ISCHILDOF_IMPL != 0;
	settings.editorOnlyData = EngineSettings::_WITH_EDITORONLY_DATA != 0;
	settings.eventGraphFastCalls = EngineSettings::_UE_BLUEPRINT_EVENTGRAPH_FASTCALLS != 0;
	settings.liveCoding = EngineSettings::_WITH_LIVE_CODING != 0;
	settings.abi = Memory::isElfImage() ? Abi::Itanium : Abi::Msvc;

	return settings;
}

void UnrealLayout::build()
{
	const auto settings = currentSettings();

	currentAbi = settings.abi;
	currentLayouts = computeLayouts(settings);

	const auto& game = currentLayouts;

	assign<UObject>(nullptr, game.Object.record,
	                {
	                    field(&UObject::ObjectFlags, game.Object.ObjectFlags),
	                    field(&UObject::InternalIndex, game.Object.InternalIndex),
	                    field(&UObject::ClassPrivate, game.Object.ClassPrivate),
	                    name(&UObject::NamePrivate, game.Object.NamePrivate),
	                    field(&UObject::OuterPrivate, game.Object.OuterPrivate),
	                });

	assign<UField>(&UObject::layout, game.Field.record, { field(&UField::Next, game.Field.Next) });

	const int enumNumNamesOffset = settings.version >= UE_5_06 ? 16 : 8;
	const int enumValuesOffset = settings.version >= UE_5_06 ? game.Enum.Names + 8 : -1;

	assign<UEnum>(&UField::layout, game.Enum.record,
	              {
	                  field(&UEnum::CppType, game.Enum.CppType),
	                  field(&UEnum::NamesData, game.Enum.Names),
	                  field(&UEnum::ValuesData, enumValuesOffset),
	                  field(&UEnum::NumNames, game.Enum.Names + enumNumNamesOffset),
	                  field(&UEnum::CppForm, game.Enum.CppForm),
	              });

	assign<UStruct>(&UField::layout, game.Struct.record,
	                {
	                    field(&UStruct::SuperStruct, game.Struct.SuperStruct),
	                    field(&UStruct::Children, game.Struct.Children),
	                    field(&UStruct::ChildProperties, game.Struct.ChildProperties),
	                    field(&UStruct::PropertiesSize, game.Struct.PropertiesSize),
	                    field(&UStruct::MinAlignment, game.Struct.MinAlignment),
	                });

	assign<UFunction>(&UStruct::layout, game.Function.record,
	                  {
	                      field(&UFunction::FunctionFlags, game.Function.FunctionFlags),
	                      field(&UFunction::NumParms, game.Function.NumParms),
	                      field(&UFunction::ParmsSize, game.Function.ParmsSize),
	                      field(&UFunction::ReturnValueOffset, game.Function.ReturnValueOffset),
	                      field(&UFunction::RPCId, game.Function.RPCId),
	                      field(&UFunction::RPCResponseId, game.Function.RPCResponseId),
	                      field(&UFunction::FirstPropertyToInit, game.Function.FirstPropertyToInit),
	                      field(&UFunction::EventGraphFunction, game.Function.EventGraphFunction),
	                      field(&UFunction::EventGraphCallOffset, game.Function.EventGraphCallOffset),
	                      field(&UFunction::SingletonPtr, game.Function.SingletonPtr),
	                      field(&UFunction::Func, game.Function.Func),
	                  });

	assign<UProperty>(&UField::layout, game.Property.record,
	                  {
	                      field(&UProperty::ArrayDim, game.Property.ArrayDim),
	                      field(&UProperty::ElementSize, game.Property.ElementSize),
	                      field(&UProperty::PropertyFlags, game.Property.PropertyFlags),
	                      field(&UProperty::RepIndex, game.Property.RepIndex),
	                      field(&UProperty::BlueprintReplicationCondition, game.Property.BlueprintReplicationCondition),
	                      field(&UProperty::Offset, game.Property.Offset),
	                      name(&UProperty::RepNotifyFunc, game.Property.RepNotifyFunc),
	                      field(&UProperty::PropertyLinkNext, game.Property.PropertyLinkNext),
	                      field(&UProperty::NextRef, game.Property.NextRef),
	                      field(&UProperty::DestructorLinkNext, game.Property.DestructorLinkNext),
	                      field(&UProperty::PostConstructLinkNext, game.Property.PostConstructLinkNext),
	                  });

	assign<UByteProperty>(&UProperty::layout, game.ByteProperty.record, { field(&UByteProperty::Enum, game.ByteProperty.Enum) });

	assign<UBoolProperty>(&UProperty::layout, game.BoolProperty.record,
	                      {
	                          field(&UBoolProperty::FieldSize, game.BoolProperty.FieldSize),
	                          field(&UBoolProperty::ByteOffset, game.BoolProperty.ByteOffset),
	                          field(&UBoolProperty::ByteMask, game.BoolProperty.ByteMask),
	                          field(&UBoolProperty::FieldMask, game.BoolProperty.FieldMask),
	                      });

	assign<UObjectPropertyBase>(&UProperty::layout, game.ObjectPropertyBase.record, { field(&UObjectPropertyBase::PropertyClass, game.ObjectPropertyBase.PropertyClass) });

	assign<UClassProperty>(&UObjectPropertyBase::layout, game.ClassProperty.record, { field(&UClassProperty::MetaClass, game.ClassProperty.MetaClass) });

	assign<UInterfaceProperty>(&UProperty::layout, game.InterfaceProperty.record, { field(&UInterfaceProperty::InterfaceClass, game.InterfaceProperty.InterfaceClass) });

	assign<UAssetClassProperty>(&UObjectPropertyBase::layout, game.AssetClassProperty.record, { field(&UAssetClassProperty::MetaClass, game.AssetClassProperty.MetaClass) });

	assign<UStructProperty>(&UProperty::layout, game.StructProperty.record, { field(&UStructProperty::Struct, game.StructProperty.Struct) });

	assign<UArrayProperty>(&UProperty::layout, game.ArrayProperty.record, { field(&UArrayProperty::Inner, game.ArrayProperty.Inner) });

	assign<UMapProperty>(&UProperty::layout, game.MapProperty.record,
	                     {
	                         field(&UMapProperty::KeyProp, game.MapProperty.KeyProp),
	                         field(&UMapProperty::ValueProp, game.MapProperty.ValueProp),
	                     });

	assign<USetProperty>(&UProperty::layout, game.SetProperty.record, { field(&USetProperty::ElementProp, game.SetProperty.ElementProp) });

	assign<UDelegateProperty>(&UProperty::layout, game.DelegateProperty.record, { field(&UDelegateProperty::SignatureFunction, game.DelegateProperty.SignatureFunction) });

	assign<UMulticastDelegateProperty>(&UProperty::layout, game.MulticastDelegateProperty.record,
	                                   { field(&UMulticastDelegateProperty::SignatureFunction, game.MulticastDelegateProperty.SignatureFunction) });

	assign<UEnumProperty>(&UProperty::layout, game.EnumProperty.record,
	                      {
	                          field(&UEnumProperty::UnderlyingProp, game.EnumProperty.UnderlyingProp),
	                          field(&UEnumProperty::Enum, game.EnumProperty.Enum),
	                      });

	assign<FFieldClass>(nullptr, game.FieldClass.record,
	                    {
	                        name(&FFieldClass::Name, game.FieldClass.Name),
	                        field(&FFieldClass::ClassFlags, game.FieldClass.ClassFlags),
	                        field(&FFieldClass::Id, game.FieldClass.Id),
	                        field(&FFieldClass::CastFlags, game.FieldClass.CastFlags),
	                        field(&FFieldClass::SuperClass, game.FieldClass.SuperClass),
	                        field(&FFieldClass::DefaultObject, game.FieldClass.DefaultObject),
	                        field(&FFieldClass::ConstructFn, game.FieldClass.ConstructFn),
	                        field(&FFieldClass::UnqiueNameIndexCounter, game.FieldClass.UnqiueNameIndexCounter),
	                    });

	assign<FField>(nullptr, game.FField.record,
	               {
	                   field(&FField::ClassPrivate, game.FField.ClassPrivate),
	                   field(&FField::Owner, game.FField.Owner, pointerSize),
	                   field(&FField::Next, game.FField.Next),
	                   name(&FField::NamePrivate, game.FField.NamePrivate),
	                   field(&FField::FlagsPrivate, game.FField.FlagsPrivate),
	               });

	assign<FProperty>(&FField::layout, game.FProperty.record,
	                  {
	                      field(&FProperty::ArrayDim, game.FProperty.ArrayDim),
	                      field(&FProperty::ElementSize, game.FProperty.ElementSize),
	                      field(&FProperty::PropertyFlags, game.FProperty.PropertyFlags),
	                      field(&FProperty::RepIndex, game.FProperty.RepIndex),
	                      field(&FProperty::BlueprintReplicationCondition, game.FProperty.BlueprintReplicationCondition),
	                      field(&FProperty::Offset, game.FProperty.Offset),
	                      name(&FProperty::RepNotifyFunc, game.FProperty.RepNotifyFunc),
	                      field(&FProperty::PropertyLinkNext, game.FProperty.PropertyLinkNext),
	                      field(&FProperty::NextRef, game.FProperty.NextRef),
	                      field(&FProperty::DestructorLinkNext, game.FProperty.DestructorLinkNext),
	                      field(&FProperty::PostConstructLinkNext, game.FProperty.PostConstructLinkNext),
	                  });

	assign<FObjectPropertyBase>(&FProperty::layout, game.FObjectPropertyBase.record, { field(&FObjectPropertyBase::PropertyClass, game.FObjectPropertyBase.PropertyClass) });

	assign<FSoftClassProperty>(&FProperty::layout, game.FSoftClassProperty.record, { field(&FSoftClassProperty::MetaClass, game.FSoftClassProperty.MetaClass) });

	assign<FArrayProperty>(&FProperty::layout, game.FArrayProperty.record,
	                       {
	                           field(&FArrayProperty::Inner, game.FArrayProperty.Inner),
	                           field(&FArrayProperty::ArrayFlags, game.FArrayProperty.ArrayFlags),
	                       });

	assign<FStructProperty>(&FProperty::layout, game.FStructProperty.record, { field(&FStructProperty::Struct, game.FStructProperty.Struct) });

	assign<FBoolProperty>(&FProperty::layout, game.FBoolProperty.record,
	                      {
	                          field(&FBoolProperty::FieldSize, game.FBoolProperty.FieldSize),
	                          field(&FBoolProperty::ByteOffset, game.FBoolProperty.ByteOffset),
	                          field(&FBoolProperty::ByteMask, game.FBoolProperty.ByteMask),
	                          field(&FBoolProperty::FieldMask, game.FBoolProperty.FieldMask),
	                      });

	assign<FEnumProperty>(&FProperty::layout, game.FEnumProperty.record,
	                      {
	                          field(&FEnumProperty::UnderlyingProp, game.FEnumProperty.UnderlyingProp),
	                          field(&FEnumProperty::Enum, game.FEnumProperty.Enum),
	                      });

	assign<FInterfaceProperty>(&FProperty::layout, game.FInterfaceProperty.record, { field(&FInterfaceProperty::InterfaceClass, game.FInterfaceProperty.InterfaceClass) });

	assign<FMapProperty>(&FProperty::layout, game.FMapProperty.record,
	                     {
	                         field(&FMapProperty::KeyProp, game.FMapProperty.KeyProp),
	                         field(&FMapProperty::ValueProp, game.FMapProperty.ValueProp),
	                     });

	assign<FSetProperty>(&FProperty::layout, game.FSetProperty.record, { field(&FSetProperty::ElementProp, game.FSetProperty.ElementProp) });

	assign<FFieldPathProperty>(&FProperty::layout, game.FFieldPathProperty.record, { field(&FFieldPathProperty::PropertyClass, game.FFieldPathProperty.PropertyClass) });

	assign<FByteProperty>(&FProperty::layout, game.FByteProperty.record, { field(&FByteProperty::Enum, game.FByteProperty.Enum) });

	Logger::log(LogLevel::Info, "LAYOUT", "Built %s layouts for %s (FName 0x%X, UObject 0x%X, UStruct 0x%X, FProperty 0x%X)",
	            currentAbi == Abi::Itanium ? "Itanium" : "MSVC", EngineSettings::getEngineVersion().name.c_str(), game.Name.record.size, game.Object.record.size,
	            game.Struct.record.size, game.FProperty.record.size);
}

const UnrealLayout::GameLayouts& UnrealLayout::get()
{
	return currentLayouts;
}

UnrealLayout::Abi UnrealLayout::getAbi()
{
	return currentAbi;
}

int UnrealLayout::nameSize()
{
	return currentLayouts.Name.record.size;
}

FName UnrealLayout::decodeName(const uint8_t* bytes)
{
	FName decoded;

	const auto& layout = currentLayouts.Name;

	std::memcpy(&decoded.ComparisonIndex, bytes + layout.ComparisonIndex, sizeof(decoded.ComparisonIndex));

	if (layout.Number >= 0)
		std::memcpy(&decoded.Number, bytes + layout.Number, sizeof(decoded.Number));

	if (layout.DisplayIndex >= 0)
		std::memcpy(&decoded.DisplayIndex, bytes + layout.DisplayIndex, sizeof(decoded.DisplayIndex));

	return decoded;
}

FName UnrealLayout::readName(const uint64_t address)
{
	std::array<uint8_t, sizeof(FName)> bytes{};

	if (address)
		Memory::read(reinterpret_cast<const void*>(address), bytes.data(), nameSize());

	return decodeName(bytes.data());
}

void UnrealLayout::transcode(const ClassLayout& layout, const uint8_t* gameBytes, const size_t gameByteCount, uint8_t* localObject)
{
	std::memset(localObject, 0, layout.localSize);

	for (auto current = &layout; current; current = current->base)
	{
		for (const auto& mapping : current->fields)
		{
			if (mapping.gameOffset < 0)
				continue;

			const auto gameEnd = static_cast<size_t>(mapping.gameOffset) + (mapping.isName ? nameSize() : mapping.size);
			if (gameEnd > gameByteCount)
				continue;

			if (mapping.isName)
			{
				const auto decoded = decodeName(gameBytes + mapping.gameOffset);
				std::memcpy(localObject + mapping.localOffset, &decoded, sizeof(decoded));
				continue;
			}

			std::memcpy(localObject + mapping.localOffset, gameBytes + mapping.gameOffset, mapping.size);
		}
	}
}
