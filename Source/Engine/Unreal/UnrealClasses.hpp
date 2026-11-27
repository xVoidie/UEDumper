#pragma once

#include "Common/Common.hpp"

#include "Engine/Unreal/UnrealTypes.hpp"
#include "Engine/Core/EngineCore.hpp"
#include "Engine/Core/ObjectsManager.hpp"
#include "Config/Datatypes.hpp"

#if UE_VERSION >= UE_4_25
class FField;
class FProperty;
#endif
class UProperty;
class UClass;

class UObject
{
public:
	uint64_t objectptr = 0;

	EObjectFlags ObjectFlags = RF_NoFlags;

	int32_t InternalIndex = 0;

	class UClass* ClassPrivate = nullptr;

	FName NamePrivate = FName();

	class UObject* OuterPrivate = nullptr;

	static std::string typeName() { return "UObject"; }

	bool operator==(const UObject obj) const { return obj.objectptr == objectptr; }
	bool operator==(const UObject* obj) const { return obj->objectptr == objectptr; }
	bool operator!=(const UObject obj) const { return obj.objectptr != objectptr; }

	operator bool() const { return objectptr != 0; }

	UObject* getOuter() const;

	UClass* getClass() const;

	std::string getName() const;

	static std::string getName(const FName& fName);

	std::string getFullName() const;

	std::string getCName();

	UObject* getOwnPointer() const;

	UObject* getPackageObject() const;

	UObject* getPackageObjectFnPtr() const;

	std::string getSecondPackageName() const;

	template <typename T>
	T* castTo()
	{
		return ObjectsManager::getUObject<T>(objectptr);
	}

	bool IsA(const UClass* cmp) const;

	template <typename T>
	bool IsA()
	{
		auto staticClass = T::staticClass();
		if (!staticClass)
			return false;

		return IsA(staticClass);
	}

	static UClass* staticClass();
};

class AActor : UObject
{
public:
	using UObject::UObject;

	static UClass* staticClass();
};

#if UE_VERSION >= UE_4_22
class FStructBaseChain
{
public:
	FStructBaseChain** StructBaseChainArray;
	int32_t NumStructBasesInChainMinusOne;
};
typedef FStructBaseChain* PFStructBaseChain;
#endif

class UField : public UObject
{
public:
	using UObject::UObject;

	UField* Next;

	UField* getNext() const;

	static UClass* staticClass();

#if UE_VERSION >= UE_4_22
#if USTRUCT_FAST_ISCHILDOF_IMPL
private:
	FStructBaseChain** StructBaseChainArray;
	int32_t NumStructBasesInChainMinusOne;
#endif
#endif
};

#if UE_VERSION >= UE_5_06
struct FNameData
{
	static inline constexpr uintptr_t TagDynamic = 0x1;

	static inline constexpr uintptr_t MaskPointer = ~0x1;

	FName* Names;
	int64_t* Values;
	int32_t NumValues;
};
using FEnumDataType = FNameData;
#else
using FEnumDataType = TArray<TPair<FName, int64_t>>;
#endif

class UEnum : public UField
{
public:
	using UField::UField;

	enum class ECppForm
	{
		Regular,
		Namespaced,
		EnumClass
	};

	FString CppType;

	FEnumDataType Names;

	ECppForm CppForm;

	std::vector<TPair<FName, int64_t>> getNames() const;

	static UClass* staticClass();
};

class UStruct : public UField
{
public:
	using UField::UField;

#if UE_VERSION >= UE_4_22
#if USTRUCT_FAST_ISCHILDOF_IMPL
	FStructBaseChain baseChainInheritance;
#endif
#endif

#if UE_VERSION < UE_5_03

	UStruct* SuperStruct;

	UField* Children;

#else

	UStruct* SuperStruct;

	UField* Children;
#endif

#if UE_VERSION >= UE_4_25

	FField* ChildProperties;
#endif

	int32_t PropertiesSize;

	int32_t MinAlignment;

	TArray<uint8_t> Script;

#if UE_VERSION < UE_4_25

	UProperty* PropertyLink;

	UProperty* RefLink;

	UProperty* DestructorLink;

	UProperty* PostConstructLink;

	TArray<UObject*> ScriptObjectReferences;

#else

	FProperty* PropertyLink;

	FProperty* RefLink;

	FProperty* DestructorLink;

	FProperty* PostConstructLink;

#if UE_VERSION < UE_5_03

	TArray<UObject*> ScriptAndPropertyObjectReferences;
#else

	TArray<TObjectPtr<UObject>> ScriptAndPropertyObjectReferences;

#endif

	uintptr_t UnresolvedScriptProperties;

#if WITH_EDITORONLY_DATA

	TArray<uintptr_t> PropertyWrappers;

	int32_t FieldPathSerialNumber;

#endif

#if UE_VERSION < UE_5_00

	uintptr_t UnversionedSchema = 0;
#else

	uintptr_t UnversionedGameSchema = 0;

#if WITH_EDITORONLY_DATA

	uintptr_t UnversionedEditorSchema = 0;

#if UE_VERSION > UE_5_00

	bool bHasAssetRegistrySearchableProperties;
#endif

#endif

#endif

#endif

	template <typename T>
	T* getSuper();

	UStruct* getSuper() const;

	std::vector<UObject*> getAllSupers() const;

	template <typename T>
	T* getChildren();

	UField* getChildren() const;

#if UE_VERSION >= UE_4_25
	FProperty* getChildProperties() const;
#endif

	static UClass* staticClass();
};

class UScriptStruct : public UStruct
{
public:
	using UStruct::UStruct;

	static UClass* staticClass();
};

class UFunction : public UStruct
{
public:
	using UStruct::UStruct;

	EFunctionFlags FunctionFlags;

	uint8_t NumParms;

	uint16_t ParmsSize;

	uint16_t ReturnValueOffset;

	uint16_t RPCId;

	uint16_t RPCResponseId;

	UProperty* FirstPropertyToInit;

#if UE_BLUEPRINT_EVENTGRAPH_FASTCALLS

	UFunction* EventGraphFunction;

	int32_t EventGraphCallOffset;
#endif

#if UE_VERSION >= UE_5_00
#if WITH_LIVE_CODING

	UFunction** SingletonPtr;
#endif
#endif

	uintptr_t Func;

	std::string getFunctionFlagsString() const;

	static UClass* staticClass();
};

class UClass : public UStruct
{
public:
	using UStruct::UStruct;

	static UClass* staticClass();
};

class UProperty : public UField
{
public:
	using UField::UField;

	int32_t ArrayDim;
	int32_t ElementSize;
	uint64_t PropertyFlags;
	uint16_t RepIndex;

	uint8_t BlueprintReplicationCondition;
	int32_t Offset;

	FName RepNotifyFunc;

	UProperty* PropertyLinkNext;

	UProperty* NextRef;

	UProperty* DestructorLinkNext;

	UProperty* PostConstructLinkNext;

	static UClass* staticClass();

	int32_t getOffset() const;

	fieldType getType();
};

class UNumericProperty : public UProperty
{
public:
	using UProperty::UProperty;

	static UClass* staticClass();
};

class UByteProperty : public UNumericProperty
{
public:
	using UNumericProperty::UNumericProperty;

	uintptr_t Enum;

	UEnum* getEnum() const;

	std::string typeName() const { return Enum ? "TEnumAsByte" : TYPE_UCHAR; }

	std::vector<fieldType> getSubTypes() const
	{
		if (!Enum)
			return {};

		const auto enu = getEnum();
		if (!enu)
			return {};
		return std::vector<fieldType>{ { true, PropertyType::EnumProperty, enu->getName() } };
	};
	static UClass* staticClass();
};

class UUInt16Property : public UNumericProperty
{
public:
	using UNumericProperty::UNumericProperty;

	static std::string typeName() { return TYPE_UI16; }
	static UClass* staticClass();
};

class UUInt32Property : public UNumericProperty
{
public:
	using UNumericProperty::UNumericProperty;

	static std::string typeName() { return TYPE_UI32; }
	static UClass* staticClass();
};

class UUInt64Property : public UNumericProperty
{
public:
	using UNumericProperty::UNumericProperty;

	static std::string typeName() { return TYPE_UI64; }
	static UClass* staticClass();
};

class UInt8Property : public UNumericProperty
{
public:
	using UNumericProperty::UNumericProperty;

	static std::string typeName() { return TYPE_I8; }
	static UClass* staticClass();
};

class UInt16Property : public UNumericProperty
{
public:
	using UNumericProperty::UNumericProperty;

	static std::string typeName() { return TYPE_I16; }
	static UClass* staticClass();
};

class UIntProperty : public UNumericProperty
{
public:
	using UNumericProperty::UNumericProperty;

	static std::string typeName() { return TYPE_I32; }
	static UClass* staticClass();
};

class UInt64Property : public UNumericProperty
{
public:
	using UNumericProperty::UNumericProperty;

	static std::string typeName() { return TYPE_I64; }
	static UClass* staticClass();
};

class UFloatProperty : public UNumericProperty
{
public:
	using UNumericProperty::UNumericProperty;

	static std::string typeName() { return TYPE_FLOAT; }
	static UClass* staticClass();
};

class UDoubleProperty : public UNumericProperty
{
public:
	using UNumericProperty::UNumericProperty;

	static std::string typeName() { return TYPE_DOUBLE; }
	static UClass* staticClass();
};

class UBoolProperty : public UProperty
{
public:
	using UProperty::UProperty;

	uint8_t FieldSize;

	uint8_t ByteOffset;

	uint8_t ByteMask;

	uint8_t FieldMask;

	static int getBitPosition(uint8_t byteMask);

	struct BitInfo
	{
		int bitPos;
		int additionalBitPos;
	};

	BitInfo getMissingBitsCount(const UBoolProperty& lastProp) const;

	std::string typeName() const { return FieldMask == 255 || FieldMask == ByteMask ? TYPE_BOOLEAN : TYPE_UCHAR; }

	bool isBitField() const { return FieldMask != 0xFF; }

	static UClass* staticClass();
};

class UObjectPropertyBase : public UProperty
{
public:
	using UProperty::UProperty;

	UClass* PropertyClass;

	UClass* getPropertyClass() const;

	std::string typeName() const { return getPropertyClass()->getCName(); }
	static std::string weakTypeName() { return "TWeakObjectPtr"; }
	static std::string softTypeName() { return "TSoftObjectPtr"; }
	static std::string lazyTypeName() { return "TLazyObjectPtr"; }

	std::vector<fieldType> getSubTypes() const { return std::vector<fieldType>{ { true, PropertyType::ObjectProperty, getPropertyClass()->getCName() } }; }
	static UClass* staticClass();
};

class UObjectProperty : public UObjectPropertyBase
{
public:
	using UObjectPropertyBase::UObjectPropertyBase;

	static UClass* staticClass();
};

class UClassProperty : public UObjectProperty
{
public:
	using UObjectProperty::UObjectProperty;

	UClass* MetaClass;

	UClass* getMetaClass() const;

	std::string typeName() const { return getPropertyClass()->getCName(); }

	static UClass* staticClass();
};

class UInterfaceProperty : public UProperty
{
public:
	using UProperty::UProperty;

	UProperty* InterfaceClass;

	UProperty* getInterfaceClass() const;

	static std::string typeName() { return "TScriptInterface"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getInterfaceClass()->getType() }; }

	static UClass* staticClass();
};

class UWeakObjectProperty : public UObjectPropertyBase
{
public:
	using UObjectPropertyBase::UObjectPropertyBase;

	static UClass* staticClass();
};

class USoftObjectProperty : public UObjectPropertyBase
{
public:
	using UObjectPropertyBase::UObjectPropertyBase;

	static UClass* staticClass();
};

class ULazyObjectProperty : public UObjectPropertyBase
{
public:
	using UObjectPropertyBase::UObjectPropertyBase;

	static UClass* staticClass();
};

class UAssetObjectProperty : public UObjectPropertyBase
{
public:
	using UObjectPropertyBase::UObjectPropertyBase;

	static UClass* staticClass();
};

class UAssetClassProperty : public UAssetObjectProperty
{
public:
	using UAssetObjectProperty::UAssetObjectProperty;

	uintptr_t MetaClass;

	static UClass* staticClass();
};

class UNameProperty : public UProperty
{
public:
	using UProperty::UProperty;

	static std::string typeName() { return "FName"; }
	static UClass* staticClass();
};

class UStructProperty : public UProperty
{
public:
	using UProperty::UProperty;

	UScriptStruct* Struct;

	UScriptStruct* getStruct() const;

	std::string typeName() const { return getStruct()->getCName(); }
	static UClass* staticClass();
};

class UStrProperty : public UProperty
{
public:
	using UProperty::UProperty;

	static std::string typeName() { return "FString"; }
	static UClass* staticClass();
};

class UTextProperty : public UProperty
{
public:
	using UProperty::UProperty;

	static std::string typeName() { return "FText"; }
	static UClass* staticClass();
};

class UArrayProperty : public UProperty
{
public:
	using UProperty::UProperty;

	UProperty* Inner;

	UProperty* getInner() const;

	static std::string typeName() { return "TArray"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getInner()->getType() }; }

	static UClass* staticClass();
};

class UMapProperty : public UProperty
{
public:
	using UProperty::UProperty;

	UProperty* KeyProp;
	UProperty* ValueProp;

	UProperty* getKeyProp() const;

	UProperty* getValueProp() const;

	static std::string typeName() { return "TMap"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getKeyProp()->getType(), getValueProp()->getType() }; }
	static UClass* staticClass();
};

class USetProperty : public UProperty
{
public:
	UProperty* ElementProp;

	UProperty* getElementProp() const;

	static std::string typeName() { return "TSet"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getElementProp()->getType() }; }
};

class UDelegateProperty : public UProperty
{
public:
	using UProperty::UProperty;

	UFunction* SignatureFunction;

#if UE_VERSION < UE_4_25
	static std::string typeName() { return "UDelegateProperty"; }
#else
	static std::string typeName() { return "FDelegateProperty"; }
#endif

	static UClass* staticClass();
};

class UMulticastDelegateProperty : public UProperty
{
public:
	using UProperty::UProperty;

	UFunction* SignatureFunction;

#if UE_VERSION < UE_4_25
	static std::string typeName() { return "UMulticastDelegate"; }
#else
	static std::string typeName() { return "FMulticastDelegate"; }
#endif
	static UClass* staticClass();
};

class UEnumProperty : public UProperty
{
public:
	using UProperty::UProperty;

	uintptr_t UnderlyingProp;
	UEnum* Enum;

	UEnum* getEnum() const;

	std::string typeName() const
	{
		if (const auto enu = getEnum())
			return enu->getName();
		return "";
	}

	static UClass* staticClass();
};
#if UE_VERSION >= UE_4_25

class FFieldVariant;

class FFieldClass
{
public:
	FName Name;

#if UE_VERSION >= UE_5_07

	EClassFlags ClassFlags;
#endif

	uint64_t Id;

	uint64_t CastFlags;

#if UE_VERSION < UE_5_07

	EClassFlags ClassFlags;
#endif

	FFieldClass* SuperClass;

	FField* DefaultObject;

	FField* (*ConstructFn)(const FFieldVariant&, const FName&, EObjectFlags);

	uint32_t UnqiueNameIndexCounter;

	std::string getName() const;
};

class FFieldVariant
{
public:
	union FFieldObjectUnion
	{
		FField* Field;
		UObject* Object;
	} Container;

#if UE_VERSION < UE_5_03
	bool bIsUObject;
#endif
};

class FField
{
public:
	uint64_t objectptr = 0;

	FFieldClass* ClassPrivate;

	FFieldVariant Owner;

	FField* Next;

	FName NamePrivate;

	EObjectFlags FlagsPrivate;

	operator bool() const { return ClassPrivate != nullptr; }

	FProperty* getNext() const;

	std::string getName() const;

	template <typename T>
	T* castTo()
	{
		return ObjectsManager::getFField<T>(objectptr);
	}
};

class FProperty : public FField
{
public:
	using FField::FField;

	int32_t ArrayDim;
	int32_t ElementSize;
	EPropertyFlags PropertyFlags;
	uint16_t RepIndex;

	uint8_t BlueprintReplicationCondition;
	int32_t Offset;

	FName RepNotifyFunc;

	FProperty* PropertyLinkNext;

	FProperty* NextRef;

	FProperty* DestructorLinkNext;

	FProperty* PostConstructLinkNext;

	static UClass staticClass();

	int32_t getOffset() const;

	fieldType getType();
};

class FObjectPropertyBase : public FProperty
{
public:
	UClass* PropertyClass;

	UClass* getPropertyClass() const;

	std::string typeName() const { return getPropertyClass()->getCName(); }
	static std::string weakTypeName() { return "TWeakObjectPtr"; }
	static std::string lazyTypeName() { return "TLazyObjectPtr"; }

	std::vector<fieldType> getSubTypes() const { return std::vector<fieldType>{ { true, PropertyType::ObjectProperty, getPropertyClass()->getCName() } }; }
};

class FSoftClassProperty : public FProperty
{
public:
	UClass* MetaClass;

	UClass* getMetaClass() const;

	static std::string typeName() { return "TSoftObjectPtr"; }

	std::vector<fieldType> getSubTypes() const { return std::vector<fieldType>{ { true, PropertyType::ObjectProperty, getMetaClass()->getCName() } }; }
};

class FArrayProperty : public FProperty
{
public:
#if UE_VERSION < UE_5_03
	FProperty* Inner;
	EArrayPropertyFlags ArrayFlags;
#else
	EArrayPropertyFlags ArrayFlags;
	FProperty* Inner;
#endif

	FProperty* getInner() const;

	static std::string typeName() { return "TArray"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getInner()->getType() }; }
};

class FStructProperty : public FProperty
{
public:
	UStruct* Struct;

	UStruct* getStruct() const;

	std::string typeName() const { return getStruct()->getCName(); }
};

class FBoolProperty : public FProperty
{
public:
	uint8_t FieldSize;

	uint8_t ByteOffset;

	uint8_t ByteMask;

	uint8_t FieldMask;

	static int getBitPosition(uint8_t byteMask);

	struct BitInfo
	{
		int bitPos;
		int additionalBitPos;
	};

	BitInfo getMissingBitsCount(const FBoolProperty& lastProp) const;

	std::string typeName() const { return FieldMask == 255 || FieldMask == ByteMask ? TYPE_BOOLEAN : TYPE_UCHAR; }

	bool isBitField() const { return FieldMask != 0xFF; }
};

class FEnumProperty : public FProperty
{
public:
	FProperty* UnderlyingProp;
	UEnum* Enum;

	UEnum* getEnum() const;

	std::string typeName() const { return getEnum()->getName(); }
};

class FInterfaceProperty : public FProperty
{
public:
	UClass* InterfaceClass;

	UProperty* getInterfaceClass() const;

	static std::string typeName() { return "TScriptInterface"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getInterfaceClass()->getType() }; }
};

class FMapProperty : public FProperty
{
public:
	FProperty* KeyProp;
	FProperty* ValueProp;

	FProperty* getKeyProp() const;

	FProperty* getValueProp() const;

	static std::string typeName() { return "TMap"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getKeyProp()->getType(), getValueProp()->getType() }; }
};

class FSetProperty : public FProperty
{
public:
	FProperty* ElementProp;

	FProperty* getElementProp() const;

	static std::string typeName() { return "TSet"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getElementProp()->getType() }; }
};

class FFieldPathProperty : public FProperty
{
public:
	FFieldClass* PropertyClass;

	FFieldClass* getPropertyClass() const;
	static std::string typeName() { return "TFieldPath"; }
	std::vector<fieldType> getSubTypes() const { return std::vector<fieldType>{ { true, PropertyType::StructProperty, "F" + EngineCore::FNameToString(NamePrivate) } }; }
};

class FByteProperty : public FProperty
{
public:
	UEnum* Enum;

	UEnum* getEnum() const;

	std::string typeName() const { return Enum ? "TEnumAsByte" : TYPE_CHAR; }

	std::vector<fieldType> getSubTypes() const
	{
		if (!Enum)
			return {};

		return std::vector<fieldType>{ { true, PropertyType::EnumProperty, getEnum()->getName() } };
	};
};

#endif
