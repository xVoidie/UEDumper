#pragma once

#include "Config/UEDefinitions.hpp"

#include <cstdint>
#include <string>

enum class PropertyType
{
	Unknown,
	StructProperty,
	ObjectProperty,
	SoftObjectProperty,
	LazyObjectProperty,
	FloatProperty,
	ByteProperty,
	BoolProperty,
	IntProperty,
	Int8Property,
	Int16Property,
	Int64Property,
	UInt16Property,
	UInt32Property,
	UInt64Property,
	NameProperty,
	DelegateProperty,
	SetProperty,
	ArrayProperty,
	WeakObjectProperty,
	StrProperty,
	TextProperty,
	MulticastSparseDelegateProperty,
	EnumProperty,
	DoubleProperty,
	MulticastDelegateProperty,
	ClassProperty,
	MulticastInlineDelegateProperty,
	MapProperty,
	InterfaceProperty,
	FieldPathProperty,
	SoftClassProperty
};

inline PropertyType getPropertyTypeFromString(const std::string& propertyTypeStr)
{
	static const std::unordered_map<std::string, PropertyType> propertyTypeMap = {
		{ "Unknown", PropertyType::Unknown },
		{ "StructProperty", PropertyType::StructProperty },
		{ "ObjectProperty", PropertyType::ObjectProperty },
		{ "SoftObjectProperty", PropertyType::SoftObjectProperty },
		{ "LazyObjectProperty", PropertyType::LazyObjectProperty },
		{ "FloatProperty", PropertyType::FloatProperty },
		{ "ByteProperty", PropertyType::ByteProperty },
		{ "BoolProperty", PropertyType::BoolProperty },
		{ "IntProperty", PropertyType::IntProperty },
		{ "Int8Property", PropertyType::Int8Property },
		{ "Int16Property", PropertyType::Int16Property },
		{ "Int64Property", PropertyType::Int64Property },
		{ "UInt16Property", PropertyType::UInt16Property },
		{ "UInt32Property", PropertyType::UInt32Property },
		{ "UInt64Property", PropertyType::UInt64Property },
		{ "NameProperty", PropertyType::NameProperty },
		{ "DelegateProperty", PropertyType::DelegateProperty },
		{ "SetProperty", PropertyType::SetProperty },
		{ "ArrayProperty", PropertyType::ArrayProperty },
		{ "WeakObjectProperty", PropertyType::WeakObjectProperty },
		{ "StrProperty", PropertyType::StrProperty },
		{ "TextProperty", PropertyType::TextProperty },
		{ "MulticastSparseDelegateProperty", PropertyType::MulticastSparseDelegateProperty },
		{ "EnumProperty", PropertyType::EnumProperty },
		{ "DoubleProperty", PropertyType::DoubleProperty },
		{ "MulticastDelegateProperty", PropertyType::MulticastDelegateProperty },
		{ "ClassProperty", PropertyType::ClassProperty },
		{ "MulticastInlineDelegateProperty", PropertyType::MulticastInlineDelegateProperty },
		{ "MapProperty", PropertyType::MapProperty },
		{ "InterfaceProperty", PropertyType::InterfaceProperty },
		{ "FieldPathProperty", PropertyType::FieldPathProperty },
		{ "SoftClassProperty", PropertyType::SoftClassProperty }
	};

	const auto iter = propertyTypeMap.find(propertyTypeStr);
	if (iter != propertyTypeMap.end())
	{
		return iter->second;
	}
	return PropertyType::Unknown;
}

inline std::string getStringFromPropertyType(PropertyType propertyType)
{
	static const std::unordered_map<PropertyType, std::string> propertyTypeMap = {
		{ PropertyType::Unknown, "PropertyType::Unknown" },
		{ PropertyType::StructProperty, "PropertyType::StructProperty" },
		{ PropertyType::ObjectProperty, "PropertyType::ObjectProperty" },
		{ PropertyType::SoftObjectProperty, "PropertyType::SoftObjectProperty" },
		{ PropertyType::LazyObjectProperty, "PropertyType::LazyObjectProperty" },
		{ PropertyType::FloatProperty, "PropertyType::FloatProperty" },
		{ PropertyType::ByteProperty, "PropertyType::ByteProperty" },
		{ PropertyType::BoolProperty, "PropertyType::BoolProperty" },
		{ PropertyType::IntProperty, "PropertyType::IntProperty" },
		{ PropertyType::Int8Property, "PropertyType::Int8Property" },
		{ PropertyType::Int16Property, "PropertyType::Int16Property" },
		{ PropertyType::Int64Property, "PropertyType::Int64Property" },
		{ PropertyType::UInt16Property, "PropertyType::UInt16Property" },
		{ PropertyType::UInt32Property, "PropertyType::UInt32Property" },
		{ PropertyType::UInt64Property, "PropertyType::UInt64Property" },
		{ PropertyType::NameProperty, "PropertyType::NameProperty" },
		{ PropertyType::DelegateProperty, "PropertyType::DelegateProperty" },
		{ PropertyType::SetProperty, "PropertyType::SetProperty" },
		{ PropertyType::ArrayProperty, "PropertyType::ArrayProperty" },
		{ PropertyType::WeakObjectProperty, "PropertyType::WeakObjectProperty" },
		{ PropertyType::StrProperty, "PropertyType::StrProperty" },
		{ PropertyType::TextProperty, "PropertyType::TextProperty" },
		{ PropertyType::MulticastSparseDelegateProperty, "PropertyType::MulticastSparseDelegateProperty" },
		{ PropertyType::EnumProperty, "PropertyType::EnumProperty" },
		{ PropertyType::DoubleProperty, "PropertyType::DoubleProperty" },
		{ PropertyType::MulticastDelegateProperty, "PropertyType::MulticastDelegateProperty" },
		{ PropertyType::ClassProperty, "PropertyType::ClassProperty" },
		{ PropertyType::MulticastInlineDelegateProperty, "PropertyType::MulticastInlineDelegateProperty" },
		{ PropertyType::MapProperty, "PropertyType::MapProperty" },
		{ PropertyType::InterfaceProperty, "PropertyType::InterfaceProperty" },
		{ PropertyType::FieldPathProperty, "PropertyType::FieldPathProperty" },
		{ PropertyType::SoftClassProperty, "PropertyType::SoftClassProperty" }
	};

	const auto iter = propertyTypeMap.find(propertyType);
	if (iter != propertyTypeMap.end())
	{
		return iter->second;
	}
	return "PropertyType::Unknown";
}
enum EFunctionFlags : uint32_t
{
	FUNC_None = 0x00000000,

	FUNC_Final = 0x00000001,
	FUNC_RequiredAPI = 0x00000002,
	FUNC_BlueprintAuthorityOnly = 0x00000004,
	FUNC_BlueprintCosmetic = 0x00000008,

	FUNC_Net = 0x00000040,
	FUNC_NetReliable = 0x00000080,
	FUNC_NetRequest = 0x00000100,
	FUNC_Exec = 0x00000200,
	FUNC_Native = 0x00000400,
	FUNC_Event = 0x00000800,
	FUNC_NetResponse = 0x00001000,
	FUNC_Static = 0x00002000,
	FUNC_NetMulticast = 0x00004000,

	FUNC_MulticastDelegate = 0x00010000,
	FUNC_Public = 0x00020000,
	FUNC_Private = 0x00040000,
	FUNC_Protected = 0x00080000,
	FUNC_Delegate = 0x00100000,
	FUNC_NetServer = 0x00200000,
	FUNC_HasOutParms = 0x00400000,
	FUNC_HasDefaults = 0x00800000,
	FUNC_NetClient = 0x01000000,
	FUNC_DLLImport = 0x02000000,
	FUNC_BlueprintCallable = 0x04000000,
	FUNC_BlueprintEvent = 0x08000000,
	FUNC_BlueprintPure = 0x10000000,
	FUNC_EditorOnly = 0x20000000,
	FUNC_Const = 0x40000000,
	FUNC_NetValidate = 0x80000000,

	FUNC_AllFlags = 0xFFFFFFFF,
};
enum EPropertyFlags : uint64_t
{
	CPF_None = 0,

	CPF_Edit = 0x0000000000000001,
	CPF_ConstParm = 0x0000000000000002,
	CPF_BlueprintVisible = 0x0000000000000004,
	CPF_ExportObject = 0x0000000000000008,
	CPF_BlueprintReadOnly = 0x0000000000000010,
	CPF_Net = 0x0000000000000020,
	CPF_EditFixedSize = 0x0000000000000040,
	CPF_Parm = 0x0000000000000080,
	CPF_OutParm = 0x0000000000000100,
	CPF_ZeroConstructor = 0x0000000000000200,
	CPF_ReturnParm = 0x0000000000000400,
	CPF_DisableEditOnTemplate = 0x0000000000000800,
	CPF_NonNullable = 0x0000000000001000,
	CPF_Transient = 0x0000000000002000,
	CPF_Config = 0x0000000000004000,
	CPF_RequiredParm = 0x0000000000008000,
	CPF_DisableEditOnInstance = 0x0000000000010000,
	CPF_EditConst = 0x0000000000020000,
	CPF_GlobalConfig = 0x0000000000040000,
	CPF_InstancedReference = 0x0000000000080000,

	CPF_DuplicateTransient = 0x0000000000200000,

	CPF_SaveGame = 0x0000000001000000,
	CPF_NoClear = 0x0000000002000000,

	CPF_ReferenceParm = 0x0000000008000000,
	CPF_BlueprintAssignable = 0x0000000010000000,
	CPF_Deprecated = 0x0000000020000000,
	CPF_IsPlainOldData = 0x0000000040000000,
	CPF_RepSkip = 0x0000000080000000,
	CPF_RepNotify = 0x0000000100000000,
	CPF_Interp = 0x0000000200000000,
	CPF_NonTransactional = 0x0000000400000000,
	CPF_EditorOnly = 0x0000000800000000,
	CPF_NoDestructor = 0x0000001000000000,

	CPF_AutoWeak = 0x0000004000000000,
	CPF_ContainsInstancedReference = 0x0000008000000000,
	CPF_AssetRegistrySearchable = 0x0000010000000000,
	CPF_SimpleDisplay = 0x0000020000000000,
	CPF_AdvancedDisplay = 0x0000040000000000,
	CPF_Protected = 0x0000080000000000,
	CPF_BlueprintCallable = 0x0000100000000000,
	CPF_BlueprintAuthorityOnly = 0x0000200000000000,
	CPF_TextExportTransient = 0x0000400000000000,
	CPF_NonPIEDuplicateTransient = 0x0000800000000000,
	CPF_ExposeOnSpawn = 0x0001000000000000,
	CPF_PersistentInstance = 0x0002000000000000,
	CPF_UObjectWrapper = 0x0004000000000000,
	CPF_HasGetValueTypeHash = 0x0008000000000000,
	CPF_NativeAccessSpecifierPublic = 0x0010000000000000,
	CPF_NativeAccessSpecifierProtected = 0x0020000000000000,
	CPF_NativeAccessSpecifierPrivate = 0x0040000000000000,
	CPF_SkipSerialization = 0x0080000000000000,
};

enum EObjectFlags : uint32_t
{
	RF_NoFlags = 0x00000000,

	RF_Public = 0x00000001,
	RF_Standalone = 0x00000002,
	RF_MarkAsNative = 0x00000004,
	RF_Transactional = 0x00000008,
	RF_ClassDefaultObject = 0x00000010,
	RF_ArchetypeObject = 0x00000020,
	RF_Transient = 0x00000040,

	RF_MarkAsRootSet = 0x00000080,
	RF_TagGarbageTemp = 0x00000100,

	RF_NeedInitialization = 0x00000200,
	RF_NeedLoad = 0x00000400,
	RF_KeepForCooker = 0x00000800,
	RF_NeedPostLoad = 0x00001000,
	RF_NeedPostLoadSubobjects = 0x00002000,
	RF_NewerVersionExists = 0x00004000,
	RF_BeginDestroyed = 0x00008000,
	RF_FinishDestroyed = 0x00010000,

	RF_BeingRegenerated = 0x00020000,
	RF_DefaultSubObject = 0x00040000,
	RF_WasLoaded = 0x00080000,
	RF_TextExportTransient = 0x00100000,
	RF_LoadCompleted = 0x00200000,
	RF_InheritableComponentTemplate = 0x00400000,
	RF_DuplicateTransient = 0x00800000,
	RF_StrongRefOnFrame = 0x01000000,
	RF_NonPIEDuplicateTransient = 0x02000000,
	RF_Dynamic = 0x04000000,
	RF_WillBeLoaded = 0x08000000,
};

#if UE_VERSION >= UE_4_25

enum EClassFlags
{
	CLASS_None = 0x00000000u,

	CLASS_Abstract = 0x00000001u,

	CLASS_DefaultConfig = 0x00000002u,

	CLASS_Config = 0x00000004u,

	CLASS_Transient = 0x00000008u,

	CLASS_Parsed = 0x00000010u,

	CLASS_MatchedSerializers = 0x00000020u,

	CLASS_AdvancedDisplay = 0x00000040u,

	CLASS_Native = 0x00000080u,

	CLASS_NoExport = 0x00000100u,

	CLASS_NotPlaceable = 0x00000200u,

	CLASS_PerObjectConfig = 0x00000400u,

	CLASS_ReplicationDataIsSetUp = 0x00000800u,

	CLASS_EditInlineNew = 0x00001000u,

	CLASS_CollapseCategories = 0x00002000u,

	CLASS_Interface = 0x00004000u,

	CLASS_CustomConstructor = 0x00008000u,

	CLASS_Const = 0x00010000u,

	CLASS_LayoutChanging = 0x00020000u,

	CLASS_CompiledFromBlueprint = 0x00040000u,

	CLASS_MinimalAPI = 0x00080000u,

	CLASS_RequiredAPI = 0x00100000u,

	CLASS_DefaultToInstanced = 0x00200000u,

	CLASS_TokenStreamAssembled = 0x00400000u,

	CLASS_HasInstancedReference = 0x00800000u,

	CLASS_Hidden = 0x01000000u,

	CLASS_Deprecated = 0x02000000u,

	CLASS_HideDropDown = 0x04000000u,

	CLASS_GlobalUserConfig = 0x08000000u,

	CLASS_Intrinsic = 0x10000000u,

	CLASS_Constructed = 0x20000000u,

	CLASS_ConfigDoNotCheckDefaults = 0x40000000u,

	CLASS_NewerVersionExists = 0x80000000u,
};

enum EClassCastFlags : uint64_t
{
	ECCF_None = 0x0000000000000000,

	ECCF_UField = 0x0000000000000001,
	ECCF_FInt8Property = 0x0000000000000002,
	ECCF_UEnum = 0x0000000000000004,
	ECCF_UStruct = 0x0000000000000008,
	ECCF_UScriptStruct = 0x0000000000000010,
	ECCF_UClass = 0x0000000000000020,
	ECCF_FByteProperty = 0x0000000000000040,
	ECCF_FIntProperty = 0x0000000000000080,
	ECCF_FFloatProperty = 0x0000000000000100,
	ECCF_FUInt64Property = 0x0000000000000200,
	ECCF_FClassProperty = 0x0000000000000400,
	ECCF_FUInt32Property = 0x0000000000000800,
	ECCF_FInterfaceProperty = 0x0000000000001000,
	ECCF_FNameProperty = 0x0000000000002000,
	ECCF_FStrProperty = 0x0000000000004000,
	ECCF_FProperty = 0x0000000000008000,
	ECCF_FObjectProperty = 0x0000000000010000,
	ECCF_FBoolProperty = 0x0000000000020000,
	ECCF_FUInt16Property = 0x0000000000040000,
	ECCF_UFunction = 0x0000000000080000,
	ECCF_FStructProperty = 0x0000000000100000,
	ECCF_FArrayProperty = 0x0000000000200000,
	ECCF_FInt64Property = 0x0000000000400000,
	ECCF_FDelegateProperty = 0x0000000000800000,
	ECCF_FNumericProperty = 0x0000000001000000,
	ECCF_FMulticastDelegateProperty = 0x0000000002000000,
	ECCF_FObjectPropertyBase = 0x0000000004000000,
	ECCF_FWeakObjectProperty = 0x0000000008000000,
	ECCF_FLazyObjectProperty = 0x0000000010000000,
	ECCF_FSoftObjectProperty = 0x0000000020000000,
	ECCF_FTextProperty = 0x0000000040000000,
	ECCF_FInt16Property = 0x0000000080000000,
	ECCF_FDoubleProperty = 0x0000000100000000,
	ECCF_FSoftClassProperty = 0x0000000200000000,
	ECCF_UPackage = 0x0000000400000000,
	ECCF_ULevel = 0x0000000800000000,
	ECCF_AActor = 0x0000001000000000,
	ECCF_APlayerController = 0x0000002000000000,
	ECCF_APawn = 0x0000004000000000,
	ECCF_USceneComponent = 0x0000008000000000,
	ECCF_UPrimitiveComponent = 0x0000010000000000,
	ECCF_USkinnedMeshComponent = 0x0000020000000000,
	ECCF_USkeletalMeshComponent = 0x0000040000000000,
	ECCF_UBlueprint = 0x0000080000000000,
	ECCF_UDelegateFunction = 0x0000100000000000,
	ECCF_UStaticMeshComponent = 0x0000200000000000,
	ECCF_FMapProperty = 0x0000400000000000,
	ECCF_FSetProperty = 0x0000800000000000,
	ECCF_FEnumProperty = 0x0001000000000000,
	ECCF_USparseDelegateFunction = 0x0002000000000000,
	ECCF_FMulticastInlineDelegateProperty = 0x0004000000000000,
	ECCF_FMulticastSparseDelegateProperty = 0x0008000000000000,
	ECCF_FFieldPathProperty = 0x0010000000000000,

	ECCF_FObjectPtrProperty = 0x0020000000000000,
	ECCF_FClassPtrProperty = 0x0040000000000000,
	ECCF_FLargeWorldCoordinatesRealProperty = 0x0080000000000000,

	ECCF_VerseFunctionProperty = 0x0400000000000000,
	ECCF_VerseStringProperty = 0x0800000000000000,
	ECCF_OptionProperty = 0x8000000000000000,
};

enum class EArrayPropertyFlags
{
	None,
	UsesMemoryImageAllocator
};
#endif

#if UE_VERSION < UE_4_23
typedef int32_t NAME_INDEX;

typedef NAME_INDEX FNameEntryId;

#else
typedef uint32_t FNameEntryId;
#endif

struct FName
{
	FNameEntryId ComparisonIndex = 0;

#if UE_VERSION >= UE_5_01
#if !UE_FNAME_OUTLINE_NUMBER

	FNameEntryId Number = 0;
#endif
#endif

#if WITH_CASE_PRESERVING_NAME

	FNameEntryId DisplayIndex = 0;
#endif

#if UE_VERSION < UE_5_01

	int32_t Number = 0;
#endif
};

struct FUObjectItem
{
	uintptr_t Object;

	int32_t Flags;

	int32_t ClusterRootIndex;

	int32_t SerialNumber;
#if STATS
	uintptr_t StatID;
#endif
};

template <class T>
struct TArray
{
	friend struct FString;

public:
	inline TArray()
	{
		Data = nullptr;
		Count = Max = 0;
	};

	inline int Num() const
	{
		return Count;
	};

	inline T& operator[](int i)
	{
		return Data[i];
	};

	inline const T& operator[](int i) const
	{
		return Data[i];
	};

	inline bool IsValidIndex(int i) const
	{
		return i < Num();
	}

	inline int Slack() const
	{
		return Max - Count;
	}

	inline bool RemoveSingle(const int Index)
	{
		if (Index < Count)
		{
			if (Index != Count - 1)
				Data[Index] = Data[Count - 1];

			--Count;

			return true;
		}
		return false;
	}

	inline void RemoveAt(int Index, int Length = 1)
	{
		for (; Length != 0; --Length)
		{
			if (!RemoveSingle(Index++))
				break;
		}
	}

public:
	T* Data;
	int32_t Count;
	int32_t Max;
};

inline std::string utf16ToUtf8(const char16_t* text, const size_t length)
{
	std::string result;
	result.reserve(length);

	for (size_t index = 0; index < length; index++)
	{
		uint32_t codePoint = text[index];

		if (codePoint >= 0xD800 && codePoint <= 0xDBFF && index + 1 < length && text[index + 1] >= 0xDC00 && text[index + 1] <= 0xDFFF)
		{
			codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (text[index + 1] - 0xDC00);
			index++;
		}
		else if (codePoint >= 0xD800 && codePoint <= 0xDFFF)
		{
			codePoint = '?';
		}

		if (codePoint < 0x80)
		{
			result += static_cast<char>(codePoint);
		}
		else if (codePoint < 0x800)
		{
			result += static_cast<char>(0xC0 | (codePoint >> 6));
			result += static_cast<char>(0x80 | (codePoint & 0x3F));
		}
		else if (codePoint < 0x10000)
		{
			result += static_cast<char>(0xE0 | (codePoint >> 12));
			result += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
			result += static_cast<char>(0x80 | (codePoint & 0x3F));
		}
		else
		{
			result += static_cast<char>(0xF0 | (codePoint >> 18));
			result += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
			result += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
			result += static_cast<char>(0x80 | (codePoint & 0x3F));
		}
	}

	return result;
}

struct FString : public TArray<char16_t>
{
	inline FString() {};

	inline bool IsValid() const
	{
		return Data != nullptr;
	}

	inline const char16_t* c_str() const
	{
		return Data;
	}

	std::string ToString() const
	{
		if (!Data || Count <= 0)
			return {};

		const size_t length = Data[Count - 1] == u'\0' ? Count - 1 : Count;

		return utf16ToUtf8(Data, length);
	}
};

template <typename Key, typename Value>
class TMap
{
public:
	char UnknownData[0x50];
};

class FScriptInterface
{
private:
	uint64_t* ObjectPointer;
	void* InterfacePointer;

public:
	inline uint64_t* GetObject() const
	{
		return ObjectPointer;
	}

	inline uint64_t*& GetObjectRef()
	{
		return ObjectPointer;
	}

	inline void* GetInterface() const
	{
		return ObjectPointer != nullptr ? InterfacePointer : nullptr;
	}
};

template <class InterfaceType>
class TScriptInterface : public FScriptInterface
{
public:
	inline InterfaceType* operator->() const
	{
		return (InterfaceType*)GetInterface();
	}

	inline InterfaceType& operator*() const
	{
		return *((InterfaceType*)GetInterface());
	}

	inline operator bool() const
	{
		return GetInterface() != nullptr;
	}
};

template <class TEnum>
class TEnumAsByte
{
public:
	inline TEnumAsByte()
	{
	}

	inline TEnumAsByte(TEnum _value)
	    : value(static_cast<uint8_t>(_value))
	{
	}

	explicit inline TEnumAsByte(int32_t _value)
	    : value(static_cast<uint8_t>(_value))
	{
	}

	explicit inline TEnumAsByte(uint8_t _value)
	    : value(_value)
	{
	}

	inline operator TEnum() const
	{
		return (TEnum)value;
	}

	inline TEnum GetValue() const
	{
		return (TEnum)value;
	}

private:
	uint8_t value;
};

class FWeakObjectPtr
{
public:
	int32_t ObjectIndex;
	int32_t ObjectSerialNumber;
};

template <typename UEType>
class TWeakObjectPtr : public FWeakObjectPtr
{
public:
};

template <typename TObjectID>
class TPersistentObjectPtr
{
public:
	FWeakObjectPtr WeakPtr;
	int32_t TagAtLastTest;
	TObjectID ObjectID;
};

class FUniqueObjectGuid final
{
public:
	uint32_t A;
	uint32_t B;
	uint32_t C;
	uint32_t D;
};

template <typename UEType>
class TLazyObjectPtr : public TPersistentObjectPtr<FUniqueObjectGuid>
{
public:
};

struct FSoftObjectPath_
{
public:
	FName AssetPathName;
	FString SubPathString;
};

class FSoftObjectPtr : public TPersistentObjectPtr<FSoftObjectPath_>
{
};

template <typename UEType>
class TSoftObjectPtr : public FSoftObjectPtr
{
public:
};

template <typename UEType>
class TSoftClassPtr : public FSoftObjectPtr
{
public:
};

template <typename KeyType, typename ValueType>
class TPair
{
private:
	KeyType First;
	ValueType Second;

public:
	TPair(KeyType Key, ValueType Value)
	    : First(Key), Second(Value)
	{
	}
	TPair() {};

public:
	inline KeyType& Key()
	{
		return First;
	}
	inline const KeyType& Key() const
	{
		return First;
	}
	inline ValueType& Value()
	{
		return Second;
	}
	inline const ValueType& Value() const
	{
		return Second;
	}
};

template <typename PtrType>
class TUniquePtr
{
private:
	PtrType* Ptr = nullptr;

public:
	bool IsValid() const
	{
		return Ptr != nullptr;
	}

	inline explicit operator bool() const
	{
		return IsValid();
	}

	inline bool operator!() const
	{
		return !IsValid();
	}

	inline PtrType* operator->() const
	{
		return Ptr;
	}

	inline PtrType& operator*() const
	{
		return *Ptr;
	}

	inline const PtrType*& Get() const
	{
		return Ptr;
	}

	inline PtrType*& Get()
	{
		return Ptr;
	}
};

struct FScriptMulticastDelegate
{
	char UnknownData[16];
	char b : 1;
};

class FTextData
{
public:
	char pad_0x0000[0x28];
	char16_t* Name;
	int32_t Length;
};

struct FText
{
	FTextData* Data;
	char UnknownData[0x10];
};

#if UE_VERSION >= UE_5_03

struct FObjectPtr
{
public:
	inline uint64_t Get() const
	{
		return Handle;
	}

	union
	{
		uint64_t Handle;

		uint64_t DebugPtr;
	};
};

template <typename T>
struct TObjectPtr
{
public:
	TObjectPtr()
	    : ObjectPtr()
	{
	}
	union
	{
		FObjectPtr ObjectPtr;

		T* DebugPtr;
	};
};

template <typename T>
class TNonAccessTrackedObjectPtr
{
public:
	TNonAccessTrackedObjectPtr() = default;
	explicit TNonAccessTrackedObjectPtr(T* Ptr) : ObjectPtr{ Ptr } {}

	void Set(T* Value)
	{
		ObjectPtr = Value;
	}

	T* Get() const
	{
		return ObjectPtr.ObjectPtr.Handle;
	}

	TObjectPtr<T>& GetAccessTrackedObjectPtr()
	{
		return ObjectPtr;
	}

	operator T*() const
	{
		return Get();
	}

	T* operator->() const
	{
		return Get();
	}

private:
	TObjectPtr<T> ObjectPtr{};
};
#endif
