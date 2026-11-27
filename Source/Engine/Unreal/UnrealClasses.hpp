#pragma once

#include "Common/Common.hpp"

#include "Engine/Unreal/UnrealTypes.hpp"
#include "Engine/Unreal/UnrealLayout.hpp"
#include "Engine/Core/EngineCore.hpp"
#include "Engine/Core/ObjectsManager.hpp"
#include "Config/Datatypes.hpp"
#include "Settings/EngineSettings.hpp"

class FField;
class FProperty;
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

	static inline UnrealLayout::ClassLayout layout{};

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

class FStructBaseChain
{
public:
	FStructBaseChain** StructBaseChainArray;
	int32_t NumStructBasesInChainMinusOne;
};

class UField : public UObject
{
public:
	using UObject::UObject;

	UField* Next;

	static inline UnrealLayout::ClassLayout layout{};

	UField* getNext() const;

	static UClass* staticClass();
};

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

	uint64_t NamesData = 0;

	uint64_t ValuesData = 0;

	int32_t NumNames = 0;

	ECppForm CppForm;

	static inline UnrealLayout::ClassLayout layout{};

	std::vector<TPair<FName, int64_t>> getNames() const;

	static UClass* staticClass();
};

class UStruct : public UField
{
public:
	using UField::UField;

	UStruct* SuperStruct;

	UField* Children;

	FField* ChildProperties;

	int32_t PropertiesSize;

	int32_t MinAlignment;

	static inline UnrealLayout::ClassLayout layout{};

	template <typename T>
	T* getSuper();

	UStruct* getSuper() const;

	std::vector<UObject*> getAllSupers() const;

	template <typename T>
	T* getChildren();

	UField* getChildren() const;

	FProperty* getChildProperties() const;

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

	UFunction* EventGraphFunction;

	int32_t EventGraphCallOffset;

	UFunction** SingletonPtr;

	uintptr_t Func;

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

	static UClass* staticClass();

	int32_t getOffset() const;

	fieldType getType();

private:
	fieldType getBaseType();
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

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

	UClass* getMetaClass() const;

	std::string typeName() const { return getPropertyClass()->getCName(); }

	static UClass* staticClass();
};

class UInterfaceProperty : public UProperty
{
public:
	using UProperty::UProperty;

	UProperty* InterfaceClass;

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

	UProperty* getElementProp() const;

	static std::string typeName() { return "TSet"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getElementProp()->getType() }; }
};

class UDelegateProperty : public UProperty
{
public:
	using UProperty::UProperty;

	UFunction* SignatureFunction;

	static inline UnrealLayout::ClassLayout layout{};

	static std::string typeName() { return EngineSettings::_UE_VERSION < UE_4_25 ? "UDelegateProperty" : "FDelegateProperty"; }

	static UClass* staticClass();
};

class UMulticastDelegateProperty : public UProperty
{
public:
	using UProperty::UProperty;

	UFunction* SignatureFunction;

	static inline UnrealLayout::ClassLayout layout{};

	static std::string typeName() { return EngineSettings::_UE_VERSION < UE_4_25 ? "UMulticastDelegate" : "FMulticastDelegate"; }
	static UClass* staticClass();
};

class UEnumProperty : public UProperty
{
public:
	using UProperty::UProperty;

	uintptr_t UnderlyingProp;
	UEnum* Enum;

	static inline UnrealLayout::ClassLayout layout{};

	UEnum* getEnum() const;

	std::string typeName() const
	{
		if (const auto enu = getEnum())
			return enu->getName();
		return "";
	}

	static UClass* staticClass();
};

class FFieldVariant;

class FFieldClass
{
public:
	FName Name;

	EClassFlags ClassFlags;

	uint64_t Id;

	uint64_t CastFlags;

	FFieldClass* SuperClass;

	FField* DefaultObject;

	FField* (*ConstructFn)(const FFieldVariant&, const FName&, EObjectFlags);

	uint32_t UnqiueNameIndexCounter;

	static inline UnrealLayout::ClassLayout layout{};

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

	bool bIsUObject;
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

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

	static UClass staticClass();

	int32_t getOffset() const;

	fieldType getType();

private:
	fieldType getBaseType();
};

class FObjectPropertyBase : public FProperty
{
public:
	UClass* PropertyClass;

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

	UClass* getMetaClass() const;

	static std::string typeName() { return "TSoftObjectPtr"; }

	std::vector<fieldType> getSubTypes() const { return std::vector<fieldType>{ { true, PropertyType::ObjectProperty, getMetaClass()->getCName() } }; }
};

class FArrayProperty : public FProperty
{
public:
	FProperty* Inner;

	EArrayPropertyFlags ArrayFlags;

	static inline UnrealLayout::ClassLayout layout{};

	FProperty* getInner() const;

	static std::string typeName() { return "TArray"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getInner()->getType() }; }
};

class FStructProperty : public FProperty
{
public:
	UStruct* Struct;

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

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

	static inline UnrealLayout::ClassLayout layout{};

	UEnum* getEnum() const;

	std::string typeName() const { return getEnum()->getName(); }
};

class FInterfaceProperty : public FProperty
{
public:
	UClass* InterfaceClass;

	static inline UnrealLayout::ClassLayout layout{};

	UProperty* getInterfaceClass() const;

	static std::string typeName() { return "TScriptInterface"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getInterfaceClass()->getType() }; }
};

class FMapProperty : public FProperty
{
public:
	FProperty* KeyProp;
	FProperty* ValueProp;

	static inline UnrealLayout::ClassLayout layout{};

	FProperty* getKeyProp() const;

	FProperty* getValueProp() const;

	static std::string typeName() { return "TMap"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getKeyProp()->getType(), getValueProp()->getType() }; }
};

class FSetProperty : public FProperty
{
public:
	FProperty* ElementProp;

	static inline UnrealLayout::ClassLayout layout{};

	FProperty* getElementProp() const;

	static std::string typeName() { return "TSet"; }

	std::vector<fieldType> getSubTypes() const { return std::vector{ getElementProp()->getType() }; }
};

class FFieldPathProperty : public FProperty
{
public:
	FFieldClass* PropertyClass;

	static inline UnrealLayout::ClassLayout layout{};

	FFieldClass* getPropertyClass() const;
	static std::string typeName() { return "TFieldPath"; }
	std::vector<fieldType> getSubTypes() const { return std::vector<fieldType>{ { true, PropertyType::StructProperty, "F" + EngineCore::FNameToString(NamePrivate) } }; }
};

class FByteProperty : public FProperty
{
public:
	UEnum* Enum;

	static inline UnrealLayout::ClassLayout layout{};

	UEnum* getEnum() const;

	std::string typeName() const { return Enum ? "TEnumAsByte" : TYPE_CHAR; }

	std::vector<fieldType> getSubTypes() const
	{
		if (!Enum)
			return {};

		return std::vector<fieldType>{ { true, PropertyType::EnumProperty, getEnum()->getName() } };
	};
};

