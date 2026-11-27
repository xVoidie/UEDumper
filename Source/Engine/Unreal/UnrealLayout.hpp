#pragma once

#include "Common/Common.hpp"
#include "Config/UEDefinitions.hpp"

#include <algorithm>
#include <cstdint>
#include <vector>

struct FName;

namespace UnrealLayout
{
	enum class Abi
	{
		Msvc,
		Itanium
	};

	struct Settings
	{
		int version = UE_4_27;
		bool casePreservingName = false;
		bool outlineNumber = false;
		bool fastIsChildOf = false;
		bool editorOnlyData = false;
		bool eventGraphFastCalls = false;
		bool liveCoding = false;
		Abi abi = Abi::Msvc;
	};

	struct RecordSize
	{
		int size = 0;
		int dataSize = 0;
		int alignment = 1;
	};

	class RecordBuilder
	{
	public:
		constexpr explicit RecordBuilder(const Abi abi) : abi(abi) {}

		constexpr RecordBuilder(const RecordSize& base, const Abi abi) : abi(abi), cursor(abi == Abi::Itanium ? base.dataSize : base.size), alignment(base.alignment) {}

		constexpr int add(const int fieldSize, const int fieldAlignment)
		{
			cursor = (cursor + fieldAlignment - 1) / fieldAlignment * fieldAlignment;

			const int offset = cursor;
			cursor += fieldSize;
			alignment = std::max(alignment, fieldAlignment);

			return offset;
		}

		[[nodiscard]] constexpr RecordSize finish() const { return { (cursor + alignment - 1) / alignment * alignment, cursor, alignment }; }

		[[nodiscard]] constexpr Abi getAbi() const { return abi; }

	private:
		Abi abi = Abi::Msvc;
		int cursor = 0;
		int alignment = 1;
	};

	struct NameLayout
	{
		int ComparisonIndex = -1;
		int Number = -1;
		int DisplayIndex = -1;
		RecordSize record;
	};

	struct ObjectLayout
	{
		int objectptr = -1;
		int ObjectFlags = -1;
		int InternalIndex = -1;
		int ClassPrivate = -1;
		int NamePrivate = -1;
		int OuterPrivate = -1;
		RecordSize record;
	};

	struct FieldLayout
	{
		int Next = -1;
		RecordSize record;
	};

	struct EnumLayout
	{
		int CppType = -1;
		int Names = -1;
		int CppForm = -1;
		RecordSize record;
	};

	struct StructLayout
	{
		int baseChainInheritance = -1;
		int SuperStruct = -1;
		int Children = -1;
		int ChildProperties = -1;
		int PropertiesSize = -1;
		int MinAlignment = -1;
		int Script = -1;
		int PropertyLink = -1;
		int RefLink = -1;
		int DestructorLink = -1;
		int PostConstructLink = -1;
		int ScriptObjectReferences = -1;
		int ScriptAndPropertyObjectReferences = -1;
		int UnresolvedScriptProperties = -1;
		int PropertyWrappers = -1;
		int FieldPathSerialNumber = -1;
		int UnversionedSchema = -1;
		int UnversionedGameSchema = -1;
		int UnversionedEditorSchema = -1;
		int bHasAssetRegistrySearchableProperties = -1;
		RecordSize record;
	};

	struct FunctionLayout
	{
		int FunctionFlags = -1;
		int NumParms = -1;
		int ParmsSize = -1;
		int ReturnValueOffset = -1;
		int RPCId = -1;
		int RPCResponseId = -1;
		int FirstPropertyToInit = -1;
		int EventGraphFunction = -1;
		int EventGraphCallOffset = -1;
		int SingletonPtr = -1;
		int Func = -1;
		RecordSize record;
	};

	struct PropertyLayout
	{
		int ArrayDim = -1;
		int ElementSize = -1;
		int PropertyFlags = -1;
		int RepIndex = -1;
		int BlueprintReplicationCondition = -1;
		int Offset = -1;
		int RepNotifyFunc = -1;
		int PropertyLinkNext = -1;
		int NextRef = -1;
		int DestructorLinkNext = -1;
		int PostConstructLinkNext = -1;
		RecordSize record;
	};

	struct BytePropertyLayout
	{
		int Enum = -1;
		RecordSize record;
	};

	struct BoolPropertyLayout
	{
		int FieldSize = -1;
		int ByteOffset = -1;
		int ByteMask = -1;
		int FieldMask = -1;
		RecordSize record;
	};

	struct ObjectPropertyLayout
	{
		int PropertyClass = -1;
		RecordSize record;
	};

	struct ClassPropertyLayout
	{
		int MetaClass = -1;
		RecordSize record;
	};

	struct InterfacePropertyLayout
	{
		int InterfaceClass = -1;
		RecordSize record;
	};

	struct StructPropertyLayout
	{
		int Struct = -1;
		RecordSize record;
	};

	struct ArrayPropertyLayout
	{
		int Inner = -1;
		int ArrayFlags = -1;
		RecordSize record;
	};

	struct MapPropertyLayout
	{
		int KeyProp = -1;
		int ValueProp = -1;
		RecordSize record;
	};

	struct SetPropertyLayout
	{
		int ElementProp = -1;
		RecordSize record;
	};

	struct DelegatePropertyLayout
	{
		int SignatureFunction = -1;
		RecordSize record;
	};

	struct EnumPropertyLayout
	{
		int UnderlyingProp = -1;
		int Enum = -1;
		RecordSize record;
	};

	struct FieldClassLayout
	{
		int Name = -1;
		int ClassFlags = -1;
		int Id = -1;
		int CastFlags = -1;
		int SuperClass = -1;
		int DefaultObject = -1;
		int ConstructFn = -1;
		int UnqiueNameIndexCounter = -1;
		RecordSize record;
	};

	struct FFieldLayout
	{
		int objectptr = -1;
		int ClassPrivate = -1;
		int Owner = -1;
		int OwnerIsUObject = -1;
		int Next = -1;
		int NamePrivate = -1;
		int FlagsPrivate = -1;
		RecordSize record;
	};

	struct GameLayouts
	{
		NameLayout Name;
		ObjectLayout Object;
		FieldLayout Field;
		EnumLayout Enum;
		StructLayout Struct;
		FunctionLayout Function;
		PropertyLayout Property;
		BytePropertyLayout ByteProperty;
		BoolPropertyLayout BoolProperty;
		ObjectPropertyLayout ObjectPropertyBase;
		ClassPropertyLayout ClassProperty;
		InterfacePropertyLayout InterfaceProperty;
		ClassPropertyLayout AssetClassProperty;
		StructPropertyLayout StructProperty;
		ArrayPropertyLayout ArrayProperty;
		MapPropertyLayout MapProperty;
		SetPropertyLayout SetProperty;
		DelegatePropertyLayout DelegateProperty;
		DelegatePropertyLayout MulticastDelegateProperty;
		EnumPropertyLayout EnumProperty;
		FieldClassLayout FieldClass;
		FFieldLayout FField;
		PropertyLayout FProperty;
		ObjectPropertyLayout FObjectPropertyBase;
		ClassPropertyLayout FSoftClassProperty;
		ArrayPropertyLayout FArrayProperty;
		StructPropertyLayout FStructProperty;
		BoolPropertyLayout FBoolProperty;
		EnumPropertyLayout FEnumProperty;
		InterfacePropertyLayout FInterfaceProperty;
		MapPropertyLayout FMapProperty;
		SetPropertyLayout FSetProperty;
		ObjectPropertyLayout FFieldPathProperty;
		BytePropertyLayout FByteProperty;
		int enumNamesSize = 0;
		int fieldVariantSize = 0;
	};

	inline constexpr int pointerSize = 8;
	inline constexpr int arraySize = 16;

	constexpr PropertyLayout computePropertyLayout(const RecordSize& base, const Abi abi, const int nameSize)
	{
		PropertyLayout layout;
		RecordBuilder property(base, abi);

		layout.ArrayDim = property.add(4, 4);
		layout.ElementSize = property.add(4, 4);
		layout.PropertyFlags = property.add(8, 8);
		layout.RepIndex = property.add(2, 2);
		layout.BlueprintReplicationCondition = property.add(1, 1);
		layout.Offset = property.add(4, 4);
		layout.RepNotifyFunc = property.add(nameSize, 4);
		layout.PropertyLinkNext = property.add(pointerSize, pointerSize);
		layout.NextRef = property.add(pointerSize, pointerSize);
		layout.DestructorLinkNext = property.add(pointerSize, pointerSize);
		layout.PostConstructLinkNext = property.add(pointerSize, pointerSize);
		layout.record = property.finish();

		return layout;
	}

	constexpr int addPointer(RecordBuilder& builder)
	{
		return builder.add(pointerSize, pointerSize);
	}

	constexpr GameLayouts computeLayouts(const Settings& settings)
	{
		GameLayouts layouts;

		const auto version = settings.version;
		const auto abi = settings.abi;
		const bool hasStructBaseChain = version >= UE_4_22 && settings.fastIsChildOf;
		const bool hasFieldProperties = version >= UE_4_25;

		RecordBuilder name(abi);
		layouts.Name.ComparisonIndex = name.add(4, 4);

		if (version >= UE_5_01 && !settings.outlineNumber)
			layouts.Name.Number = name.add(4, 4);

		if (settings.casePreservingName)
			layouts.Name.DisplayIndex = name.add(4, 4);

		if (version < UE_5_01)
			layouts.Name.Number = name.add(4, 4);

		layouts.Name.record = name.finish();

		const auto nameSize = layouts.Name.record.size;

		RecordBuilder object(abi);
		layouts.Object.objectptr = addPointer(object);
		layouts.Object.ObjectFlags = object.add(4, 4);
		layouts.Object.InternalIndex = object.add(4, 4);
		layouts.Object.ClassPrivate = addPointer(object);
		layouts.Object.NamePrivate = object.add(nameSize, 4);
		layouts.Object.OuterPrivate = addPointer(object);
		layouts.Object.record = object.finish();

		RecordBuilder field(layouts.Object.record, abi);
		layouts.Field.Next = addPointer(field);

		layouts.Field.record = field.finish();

		layouts.enumNamesSize = version >= UE_5_06 ? 24 : arraySize;

		RecordBuilder enumBuilder(layouts.Field.record, abi);
		layouts.Enum.CppType = enumBuilder.add(arraySize, pointerSize);
		layouts.Enum.Names = enumBuilder.add(layouts.enumNamesSize, pointerSize);
		layouts.Enum.CppForm = enumBuilder.add(4, 4);
		layouts.Enum.record = enumBuilder.finish();

		RecordBuilder structBuilder(layouts.Field.record, abi);

		if (hasStructBaseChain)
			layouts.Struct.baseChainInheritance = structBuilder.add(16, pointerSize);

		layouts.Struct.SuperStruct = addPointer(structBuilder);
		layouts.Struct.Children = addPointer(structBuilder);

		if (hasFieldProperties)
			layouts.Struct.ChildProperties = addPointer(structBuilder);

		layouts.Struct.PropertiesSize = structBuilder.add(4, 4);
		layouts.Struct.MinAlignment = structBuilder.add(4, 4);
		layouts.Struct.Script = structBuilder.add(arraySize, pointerSize);
		layouts.Struct.PropertyLink = addPointer(structBuilder);
		layouts.Struct.RefLink = addPointer(structBuilder);
		layouts.Struct.DestructorLink = addPointer(structBuilder);
		layouts.Struct.PostConstructLink = addPointer(structBuilder);

		if (!hasFieldProperties)
		{
			layouts.Struct.ScriptObjectReferences = structBuilder.add(arraySize, pointerSize);
		}
		else
		{
			layouts.Struct.ScriptAndPropertyObjectReferences = structBuilder.add(arraySize, pointerSize);
			layouts.Struct.UnresolvedScriptProperties = addPointer(structBuilder);

			if (settings.editorOnlyData)
			{
				layouts.Struct.PropertyWrappers = structBuilder.add(arraySize, pointerSize);
				layouts.Struct.FieldPathSerialNumber = structBuilder.add(4, 4);
			}

			if (version < UE_5_00)
			{
				layouts.Struct.UnversionedSchema = addPointer(structBuilder);
			}
			else
			{
				layouts.Struct.UnversionedGameSchema = addPointer(structBuilder);

				if (settings.editorOnlyData)
				{
					layouts.Struct.UnversionedEditorSchema = addPointer(structBuilder);

					if (version > UE_5_00)
						layouts.Struct.bHasAssetRegistrySearchableProperties = structBuilder.add(1, 1);
				}
			}
		}

		layouts.Struct.record = structBuilder.finish();

		RecordBuilder function(layouts.Struct.record, abi);
		layouts.Function.FunctionFlags = function.add(4, 4);
		layouts.Function.NumParms = function.add(1, 1);
		layouts.Function.ParmsSize = function.add(2, 2);
		layouts.Function.ReturnValueOffset = function.add(2, 2);
		layouts.Function.RPCId = function.add(2, 2);
		layouts.Function.RPCResponseId = function.add(2, 2);
		layouts.Function.FirstPropertyToInit = addPointer(function);

		if (settings.eventGraphFastCalls)
		{
			layouts.Function.EventGraphFunction = addPointer(function);
			layouts.Function.EventGraphCallOffset = function.add(4, 4);
		}

		if (version >= UE_5_00 && settings.liveCoding)
			layouts.Function.SingletonPtr = addPointer(function);

		layouts.Function.Func = addPointer(function);
		layouts.Function.record = function.finish();

		layouts.Property = computePropertyLayout(layouts.Field.record, abi, nameSize);

		const auto singlePointer = [abi](const RecordSize& base, int& pointerOffset)
		{
			RecordBuilder builder(base, abi);
			pointerOffset = addPointer(builder);
			return builder.finish();
		};

		const auto pointerPair = [abi](const RecordSize& base, int& firstOffset, int& secondOffset)
		{
			RecordBuilder builder(base, abi);
			firstOffset = addPointer(builder);
			secondOffset = addPointer(builder);
			return builder.finish();
		};

		const auto boolProperty = [abi](const RecordSize& base, BoolPropertyLayout& layout)
		{
			RecordBuilder builder(base, abi);
			layout.FieldSize = builder.add(1, 1);
			layout.ByteOffset = builder.add(1, 1);
			layout.ByteMask = builder.add(1, 1);
			layout.FieldMask = builder.add(1, 1);
			layout.record = builder.finish();
		};

		const auto& property = layouts.Property.record;

		layouts.ByteProperty.record = singlePointer(property, layouts.ByteProperty.Enum);
		boolProperty(property, layouts.BoolProperty);
		layouts.ObjectPropertyBase.record = singlePointer(property, layouts.ObjectPropertyBase.PropertyClass);
		layouts.ClassProperty.record = singlePointer(layouts.ObjectPropertyBase.record, layouts.ClassProperty.MetaClass);
		layouts.InterfaceProperty.record = singlePointer(property, layouts.InterfaceProperty.InterfaceClass);
		layouts.AssetClassProperty.record = singlePointer(layouts.ObjectPropertyBase.record, layouts.AssetClassProperty.MetaClass);
		layouts.StructProperty.record = singlePointer(property, layouts.StructProperty.Struct);
		layouts.ArrayProperty.record = singlePointer(property, layouts.ArrayProperty.Inner);
		layouts.MapProperty.record = pointerPair(property, layouts.MapProperty.KeyProp, layouts.MapProperty.ValueProp);
		layouts.SetProperty.record = singlePointer(property, layouts.SetProperty.ElementProp);
		layouts.DelegateProperty.record = singlePointer(property, layouts.DelegateProperty.SignatureFunction);
		layouts.MulticastDelegateProperty.record = singlePointer(property, layouts.MulticastDelegateProperty.SignatureFunction);
		layouts.EnumProperty.record = pointerPair(property, layouts.EnumProperty.UnderlyingProp, layouts.EnumProperty.Enum);

		RecordBuilder fieldClass(abi);
		layouts.FieldClass.Name = fieldClass.add(nameSize, 4);

		if (version >= UE_5_07)
			layouts.FieldClass.ClassFlags = fieldClass.add(4, 4);

		layouts.FieldClass.Id = fieldClass.add(8, 8);
		layouts.FieldClass.CastFlags = fieldClass.add(8, 8);

		if (version < UE_5_07)
			layouts.FieldClass.ClassFlags = fieldClass.add(4, 4);

		layouts.FieldClass.SuperClass = addPointer(fieldClass);
		layouts.FieldClass.DefaultObject = addPointer(fieldClass);
		layouts.FieldClass.ConstructFn = addPointer(fieldClass);
		layouts.FieldClass.UnqiueNameIndexCounter = fieldClass.add(4, 4);
		layouts.FieldClass.record = fieldClass.finish();

		layouts.fieldVariantSize = version < UE_5_03 ? 16 : pointerSize;

		RecordBuilder fieldBuilder(abi);
		layouts.FField.objectptr = addPointer(fieldBuilder);
		layouts.FField.ClassPrivate = addPointer(fieldBuilder);
		layouts.FField.Owner = fieldBuilder.add(layouts.fieldVariantSize, pointerSize);

		if (version < UE_5_03)
			layouts.FField.OwnerIsUObject = layouts.FField.Owner + pointerSize;

		layouts.FField.Next = addPointer(fieldBuilder);
		layouts.FField.NamePrivate = fieldBuilder.add(nameSize, 4);
		layouts.FField.FlagsPrivate = fieldBuilder.add(4, 4);
		layouts.FField.record = fieldBuilder.finish();

		layouts.FProperty = computePropertyLayout(layouts.FField.record, abi, nameSize);

		const auto& fieldProperty = layouts.FProperty.record;

		layouts.FObjectPropertyBase.record = singlePointer(fieldProperty, layouts.FObjectPropertyBase.PropertyClass);
		layouts.FSoftClassProperty.record = singlePointer(fieldProperty, layouts.FSoftClassProperty.MetaClass);

		RecordBuilder arrayProperty(fieldProperty, abi);

		if (version < UE_5_03)
		{
			layouts.FArrayProperty.Inner = addPointer(arrayProperty);
			layouts.FArrayProperty.ArrayFlags = arrayProperty.add(4, 4);
		}
		else
		{
			layouts.FArrayProperty.ArrayFlags = arrayProperty.add(4, 4);
			layouts.FArrayProperty.Inner = addPointer(arrayProperty);
		}

		layouts.FArrayProperty.record = arrayProperty.finish();

		layouts.FStructProperty.record = singlePointer(fieldProperty, layouts.FStructProperty.Struct);
		boolProperty(fieldProperty, layouts.FBoolProperty);
		layouts.FEnumProperty.record = pointerPair(fieldProperty, layouts.FEnumProperty.UnderlyingProp, layouts.FEnumProperty.Enum);
		layouts.FInterfaceProperty.record = singlePointer(fieldProperty, layouts.FInterfaceProperty.InterfaceClass);
		layouts.FMapProperty.record = pointerPair(fieldProperty, layouts.FMapProperty.KeyProp, layouts.FMapProperty.ValueProp);
		layouts.FSetProperty.record = singlePointer(fieldProperty, layouts.FSetProperty.ElementProp);
		layouts.FFieldPathProperty.record = singlePointer(fieldProperty, layouts.FFieldPathProperty.PropertyClass);
		layouts.FByteProperty.record = singlePointer(fieldProperty, layouts.FByteProperty.Enum);

		return layouts;
	}

	struct FieldMapping
	{
		int localOffset = 0;
		int gameOffset = -1;
		int size = 0;
		bool isName = false;
	};

	struct ClassLayout
	{
		const ClassLayout* base = nullptr;
		RecordSize game;
		int localSize = 0;
		std::vector<FieldMapping> fields;

		[[nodiscard]] bool includes(const ClassLayout& other) const
		{
			for (auto current = this; current; current = current->base)
			{
				if (current == &other)
					return true;
			}

			return false;
		}
	};

	[[nodiscard]] Settings currentSettings();

	void build();

	[[nodiscard]] const GameLayouts& get();

	[[nodiscard]] Abi getAbi();

	[[nodiscard]] int nameSize();

	[[nodiscard]] FName decodeName(const uint8_t* bytes);

	[[nodiscard]] FName readName(uint64_t address);

	void transcode(const ClassLayout& layout, const uint8_t* gameBytes, size_t gameByteCount, uint8_t* localObject);
}
