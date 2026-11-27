#pragma once

inline void overrideStructs()
{
	const auto& game = UnrealLayout::get();

	EngineStructs::Struct uObject;
	uObject.fullName = "/Script/CoreUObject.Object";
	uObject.cppName = "UObject";
	uObject.size = game.Object.record.size;
	uObject.maxSize = uObject.size;
	uObject.inherited = false;
	uObject.isClass = true;

	uObject.definedMembers = std::vector<EngineStructs::Member>{

		{ { false, PropertyType::ObjectProperty, "uint64_t" }, "vtable", game.Object.objectptr, 8 },

		{ { true, PropertyType::EnumProperty, "EObjectFlags" }, "ObjectFlags", game.Object.ObjectFlags, sizeof(EObjectFlags) },

		{ { false, PropertyType::IntProperty, "int" }, "InternalIndex", game.Object.InternalIndex, 4 },

		{ { true, PropertyType::ObjectProperty, "UClass" }, "ClassPrivate", game.Object.ClassPrivate, 8 },

		{ { true, PropertyType::NameProperty, "FName" }, "NamePrivate", game.Object.NamePrivate, game.Name.record.size },

		{ { true, PropertyType::ObjectProperty, "UObject" }, "OuterPrivate", game.Object.OuterPrivate, 8 }
	};

	EngineCore::overrideStruct(uObject);

	EngineStructs::Struct uField;
	uField.fullName = "/Script/CoreUObject.Field";
	uField.cppName = "UField";
	uField.size = game.Field.record.size;
	uField.maxSize = uField.size;
	uField.isClass = true;
	uField.inherited = true;

	uField.superNames = std::vector<std::string>{ "UObject" };
	uField.definedMembers = std::vector<EngineStructs::Member>{
		{ { true, PropertyType::ObjectProperty, "UField" }, "Next", game.Field.Next, 8 },
	};

	EngineCore::overrideStruct(uField);

	EngineStructs::Struct uStruct;
	const bool usesLowercaseStruct = EngineSettings::_UE_VERSION == UE_4_25 && EngineSettings::_USE_LOWERCASE_STRUCT;

	uStruct.fullName = usesLowercaseStruct ? "/Script/CoreUObject.struct" : "/Script/CoreUObject.Struct";
	uStruct.cppName = "UStruct";
	uStruct.size = game.Struct.record.size;
	uStruct.maxSize = uStruct.size;
	uStruct.isClass = true;
	uStruct.inherited = true;

	uStruct.superNames = std::vector<std::string>{ "UField", "UObject" };
	uStruct.definedMembers = std::vector<EngineStructs::Member>{
		{ { true, PropertyType::ObjectProperty, "UStruct" }, "SuperStruct", game.Struct.SuperStruct, 8 },
		{ { true, PropertyType::ObjectProperty, "UField" }, "Children", game.Struct.Children, 8 }
	};

	if (game.Struct.baseChainInheritance >= 0)
	{
		uStruct.definedMembers.push_back({ { false, PropertyType::ObjectProperty, "FStructBaseChain**" }, "StructBaseChainArray", game.Struct.baseChainInheritance, 8 });
		uStruct.definedMembers.push_back({ { false, PropertyType::IntProperty, TYPE_I32 }, "NumStructBasesInChainMinusOne", game.Struct.baseChainInheritance + 8, 8 });
	}

	std::ranges::sort(uStruct.definedMembers, {}, &EngineStructs::Member::offset);

	EngineCore::overrideStruct(uStruct);
}

inline void addStructs()
{
	const auto& game = UnrealLayout::get();

	EngineStructs::Struct Fname;
	Fname.fullName = "/Custom/FName";
	Fname.cppName = "FName";
	Fname.size = game.Name.record.size;
	Fname.maxSize = Fname.size;
	Fname.isClass = false;
	Fname.inherited = false;

	Fname.definedMembers = std::vector<EngineStructs::Member>{
		{ { false, PropertyType::IntProperty, "int" }, "ComparisonIndex", game.Name.ComparisonIndex, 4 },
	};

	if (game.Name.Number >= 0)
		Fname.definedMembers.push_back({ { false, PropertyType::IntProperty, "int" }, "Number", game.Name.Number, 4 });

	if (game.Name.DisplayIndex >= 0)
		Fname.definedMembers.push_back({ { false, PropertyType::IntProperty, "int" }, "DisplayIndex", game.Name.DisplayIndex, 4 });

	std::ranges::sort(Fname.definedMembers, {}, &EngineStructs::Member::offset);

	EngineCore::createStruct(Fname);

	EngineStructs::Struct Tarray;
	Tarray.fullName = "/Custom/TArray";
	Tarray.cppName = "TArray";
	Tarray.isClass = false;
	Tarray.size = sizeof(TArray<uint64_t>);
	Tarray.maxSize = Tarray.size;
	Tarray.inherited = false;
	int TarrayOffset = 0;
	Tarray.definedMembers = std::vector<EngineStructs::Member>{
		{ { false, PropertyType::ObjectProperty, "T" }, "Data", TarrayOffset, 8 },
		{ { false, PropertyType::IntProperty, TYPE_I32 }, "Count", TarrayOffset += 8, 4 },
		{ { false, PropertyType::IntProperty, TYPE_I32 }, "Max", TarrayOffset += 4, 4 },
	};

	EngineCore::createStruct(Tarray);

	EngineStructs::Struct Fstring;
	Fstring.fullName = "/Custom/FString";
	Fstring.cppName = "FString";
	Fstring.isClass = false;
	Fstring.size = sizeof(FString);
	Fstring.maxSize = Fstring.size;
	Fstring.inherited = true;
	Fstring.superNames = { "TArray" };
	Fstring.definedMembers = std::vector<EngineStructs::Member>{};

	EngineCore::createStruct(Fstring);

	EngineStructs::Struct TenumAsByte;
	TenumAsByte.fullName = "/Custom/TEnumAsByte";
	TenumAsByte.cppName = "TEnumAsByte";
	TenumAsByte.isClass = true;
	TenumAsByte.size = sizeof(TEnumAsByte<PropertyType>);
	TenumAsByte.maxSize = TenumAsByte.size;
	TenumAsByte.definedMembers = std::vector<EngineStructs::Member>{
		{ { false, PropertyType::Int8Property, TYPE_UI8 }, "value", 0, 1 },
	};

	EngineCore::createStruct(TenumAsByte);

	EngineStructs::Struct FweakObjectPtr;
	FweakObjectPtr.fullName = "/Custom/FWeakObjectPtr";
	FweakObjectPtr.cppName = "FWeakObjectPtr";
	FweakObjectPtr.isClass = true;
	FweakObjectPtr.size = sizeof(FWeakObjectPtr);
	FweakObjectPtr.maxSize = FweakObjectPtr.size;
	FweakObjectPtr.definedMembers = std::vector<EngineStructs::Member>{
		{ { false, PropertyType::IntProperty, TYPE_I32 }, "ObjectIndex", 0, 4 },
		{ { false, PropertyType::IntProperty, TYPE_I32 }, "ObjectSerialNumber", 4, 4 },
	};

	EngineCore::createStruct(FweakObjectPtr);

	EngineStructs::Struct TweakObjectPtr;
	TweakObjectPtr.fullName = "/Custom/TWeakObjectPtr";
	TweakObjectPtr.cppName = "TWeakObjectPtr";
	TweakObjectPtr.isClass = true;
	TweakObjectPtr.size = sizeof(TWeakObjectPtr<int>);
	TweakObjectPtr.maxSize = TweakObjectPtr.size;
	TweakObjectPtr.superNames = { "FWeakObjectPtr" };
	TweakObjectPtr.definedMembers = std::vector<EngineStructs::Member>{};

	EngineCore::createStruct(TweakObjectPtr);

	EngineStructs::Struct TpersistentObjectPtr;
	TpersistentObjectPtr.fullName = "/Custom/TPersistentObjectPtr";
	TpersistentObjectPtr.cppName = "TPersistentObjectPtr";
	TpersistentObjectPtr.isClass = true;
	TpersistentObjectPtr.size = sizeof(TPersistentObjectPtr<int>);
	TpersistentObjectPtr.maxSize = TpersistentObjectPtr.size;
	TpersistentObjectPtr.noFixedSize = true;
	TpersistentObjectPtr.definedMembers = std::vector<EngineStructs::Member>{
		{ { true, PropertyType::ObjectProperty, "FWeakObjectPtr" }, "WeakPtr", 0, 8 },
		{ { false, PropertyType::IntProperty, TYPE_I32 }, "TagAtLastTest", 8, 4 },
		{ { false, PropertyType::ObjectProperty, "TObjectID" }, "ObjectID", 12, 4 },
	};

	EngineCore::createStruct(TpersistentObjectPtr);

	EngineStructs::Struct FuniqueObjectGuid;
	FuniqueObjectGuid.fullName = "/Custom/FUniqueObjectGuid";
	FuniqueObjectGuid.cppName = "FUniqueObjectGuid";
	FuniqueObjectGuid.isClass = true;
	FuniqueObjectGuid.size = sizeof(FUniqueObjectGuid);
	FuniqueObjectGuid.maxSize = FuniqueObjectGuid.size;
	FuniqueObjectGuid.definedMembers = std::vector<EngineStructs::Member>{
		{ { false, PropertyType::UInt32Property, TYPE_UI32 }, "A", 0, 4 },
		{ { false, PropertyType::UInt32Property, TYPE_UI32 }, "B", 4, 4 },
		{ { false, PropertyType::UInt32Property, TYPE_UI32 }, "C", 8, 4 },
		{ { false, PropertyType::UInt32Property, TYPE_UI32 }, "D", 12, 4 },
	};

	EngineCore::createStruct(FuniqueObjectGuid);

	EngineStructs::Struct TlazyObjectPtr;
	TlazyObjectPtr.fullName = "/Custom/TLazyObjectPtr";
	TlazyObjectPtr.cppName = "TLazyObjectPtr";
	TlazyObjectPtr.isClass = true;
	TlazyObjectPtr.size = sizeof(TLazyObjectPtr<int>);
	TlazyObjectPtr.maxSize = TlazyObjectPtr.size;
	TlazyObjectPtr.noFixedSize = true;
	TlazyObjectPtr.superNames = { "TPersistentObjectPtr" };
	TlazyObjectPtr.definedMembers = std::vector<EngineStructs::Member>{
		{ { true, PropertyType::ObjectProperty, "FWeakObjectPtr" }, "WeakPtr", 0, 8 },
		{ { false, PropertyType::IntProperty, TYPE_I32 }, "TagAtLastTest", 8, 4 },
		{ { false, PropertyType::ObjectProperty, "TObjectID" }, "ObjectID", 12, 4 },
	};

	EngineCore::createStruct(TlazyObjectPtr);

	EngineStructs::Struct FsoftObjectPtr;
	FsoftObjectPtr.fullName = "/Custom/FSoftObjectPtr";
	FsoftObjectPtr.cppName = "FSoftObjectPtr";
	FsoftObjectPtr.isClass = true;
	FsoftObjectPtr.size = sizeof(FSoftObjectPtr);
	FsoftObjectPtr.noFixedSize = true;
	FsoftObjectPtr.maxSize = FsoftObjectPtr.size;
	FsoftObjectPtr.definedMembers = std::vector<EngineStructs::Member>{};

	EngineCore::createStruct(FsoftObjectPtr);

	EngineStructs::Struct TsoftObjectPtr;
	TsoftObjectPtr.fullName = "/Custom/TSoftObjectPtr";
	TsoftObjectPtr.cppName = "TSoftObjectPtr";
	TsoftObjectPtr.isClass = true;
	TsoftObjectPtr.size = sizeof(TSoftObjectPtr<int>);
	TsoftObjectPtr.noFixedSize = true;
	TsoftObjectPtr.maxSize = TsoftObjectPtr.size;
	TsoftObjectPtr.superNames = { "FSoftObjectPtr" };
	TsoftObjectPtr.definedMembers = std::vector<EngineStructs::Member>{};

	EngineCore::createStruct(TsoftObjectPtr);

	EngineStructs::Struct TsoftClassPtr;
	TsoftClassPtr.fullName = "/Custom/TSoftClassPtr";
	TsoftClassPtr.cppName = "TSoftClassPtr";
	TsoftClassPtr.isClass = true;
	TsoftClassPtr.size = sizeof(TSoftClassPtr<int>);
	TsoftClassPtr.noFixedSize = true;
	TsoftClassPtr.maxSize = TsoftClassPtr.size;
	TsoftClassPtr.superNames = { "FSoftObjectPtr" };
	TsoftClassPtr.definedMembers = std::vector<EngineStructs::Member>{};

	EngineCore::createStruct(TsoftClassPtr);

	EngineStructs::Struct FtextData;
	FtextData.fullName = "/Custom/FTextData";
	FtextData.cppName = "FTextData";
	FtextData.isClass = false;
	FtextData.size = sizeof(FTextData);
	FtextData.maxSize = FtextData.size;
	FtextData.definedMembers = std::vector<EngineStructs::Member>{
		{ { false, PropertyType::Unknown, "wchar_t*" }, "Name", 0x28, 8 },
		{ { false, PropertyType::IntProperty, TYPE_I32 }, "Length", 0x30, 4 },
	};

	EngineCore::createStruct(FtextData);

	EngineStructs::Struct Ftext;
	Ftext.fullName = "/Custom/FText";
	Ftext.cppName = "FText";
	Ftext.isClass = false;
	Ftext.size = sizeof(FText);
	Ftext.maxSize = Ftext.size;
	Ftext.definedMembers = std::vector<EngineStructs::Member>{
		{ { true, PropertyType::ObjectProperty, "FTextData" }, "Data", 0, 8 },
	};

	EngineCore::createStruct(Ftext);

	EngineStructs::Struct Tmap;
	Tmap.fullName = "/Custom/TMap";
	Tmap.cppName = "TMap";
	Tmap.isClass = false;
	Tmap.size = sizeof(TMap<int, int>);
	Tmap.maxSize = Tmap.size;
	Tmap.noFixedSize = true;
	Tmap.definedMembers = std::vector<EngineStructs::Member>{
		{ { true, PropertyType::ObjectProperty, "TArray" }, "Data", 0, 16 },
		{ { false, PropertyType::ArrayProperty, TYPE_UCHAR }, "UnknownData01[0x40]", 16, 0x40 },
	};

	EngineCore::createStruct(Tmap);

	EngineStructs::Struct StructBaseChain;
	StructBaseChain.fullName = "/Custom/FStructBaseChain";
	StructBaseChain.cppName = "FStructBaseChain";
	StructBaseChain.isClass = false;
	StructBaseChain.size = sizeof(FStructBaseChain);
	StructBaseChain.maxSize = StructBaseChain.size;
	StructBaseChain.noFixedSize = true;
	StructBaseChain.definedMembers = std::vector<EngineStructs::Member>{
		{ { false, PropertyType::ObjectProperty, "FStructBaseChain**" }, "StructBaseChainArray", 0, 8 },
		{ { false, PropertyType::IntProperty, TYPE_I32 }, "NumStructBasesInChainMinusOne", 8, 8 },
	};

	EngineCore::createStruct(StructBaseChain);
}

inline void addEnums()
{
	EngineStructs::Enum EobjectFlags;
	EobjectFlags.fullName = "/Custom/EObjectFlags";
	EobjectFlags.cppName = "EObjectFlags";
	EobjectFlags.size = sizeof(EObjectFlags);
	EobjectFlags.type = TYPE_UI32;
	EobjectFlags.members = std::vector<std::pair<std::string, int>>{
		{ "RF_NoFlags", RF_NoFlags },
		{ "RF_Public", RF_Public },
		{ "RF_Standalone", RF_Standalone },
		{ "RF_MarkAsNative", RF_MarkAsNative },
		{ "RF_Transactional", RF_Transactional },
		{ "RF_ClassDefaultObject", RF_ClassDefaultObject },
		{ "RF_ArchetypeObject", RF_ArchetypeObject },
		{ "RF_Transient", RF_Transient },
		{ "RF_MarkAsRootSet", RF_MarkAsRootSet },
		{ "RF_TagGarbageTemp", RF_TagGarbageTemp },
		{ "RF_NeedInitialization", RF_NeedInitialization },
		{ "RF_NeedLoad", RF_NeedLoad },
		{ "RF_KeepForCooker", RF_KeepForCooker },
		{ "RF_NeedPostLoad", RF_NeedPostLoad },
		{ "RF_NeedPostLoadSubobjects", RF_NeedPostLoadSubobjects },
		{ "RF_NewerVersionExists", RF_NewerVersionExists },
		{ "RF_BeginDestroyed", RF_BeginDestroyed },
		{ "RF_FinishDestroyed", RF_FinishDestroyed },
		{ "RF_BeingRegenerated", RF_BeingRegenerated },
		{ "RF_DefaultSubObject", RF_DefaultSubObject },
		{ "RF_WasLoaded", RF_WasLoaded },
		{ "RF_TextExportTransient", RF_TextExportTransient },
		{ "RF_LoadCompleted", RF_LoadCompleted },
		{ "RF_InheritableComponentTemplate", RF_InheritableComponentTemplate },
		{ "RF_DuplicateTransient", RF_DuplicateTransient },
		{ "RF_StrongRefOnFrame", RF_StrongRefOnFrame },
		{ "RF_NonPIEDuplicateTransient", RF_NonPIEDuplicateTransient },
		{ "RF_Dynamic", RF_Dynamic },
		{ "RF_WillBeLoaded", RF_WillBeLoaded },
	};

	EngineCore::createEnum(EobjectFlags);
}
inline void overrideUnknownMembers()
{
	EngineStructs::Struct Engine;
	Engine.fullName = "/Script/Engine.Engine";
	Engine.cppName = "UEngine";
	Engine.definedMembers = std::vector<EngineStructs::Member>{

		{ { true, PropertyType::MulticastDelegateProperty, "FSimpleMulticastDelegate" }, "OnPostEngineInit", UnrealLayout::get().Object.record.size, 8 },

	};
	EngineCore::overrideStructMembers(Engine);
}
