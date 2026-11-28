#pragma once

#include "Common/Common.hpp"
#include "Engine/Unreal/UnrealTypes.hpp"
#include "Config/Offsets.hpp"
#include "Engine/Core/EngineStructs.hpp"
#define ENGINE_CORE class

class UEnum;
class UClass;
class UStruct;
class UFunction;
class FFieldClass;
class UProperty;

namespace EngineStructs
{
	struct Member;
	struct Struct;
	struct Enum;
	struct Function;
	struct Package;
}

ENGINE_CORE EngineCore
{
private:
	inline static uint64_t gNames;

	inline static std::unordered_map<std::string, uint64_t> fullStringCache{};

	inline static std::unordered_map<int, std::string> FNameCache{};

	friend class ObjectsManager;

	friend struct EngineStructs::Struct;

	inline static bool bSuccess = false;

	inline static std::vector<EngineStructs::Package> packages{};

	inline static std::unordered_map<std::string, ObjectInfo> packageObjectInfos;

	inline static std::vector<std::string> unknownProperties{};

	inline static std::unordered_map<std::string, EngineStructs::Struct> overridingStructs{};

	inline static std::vector<EngineStructs::Struct> customStructs{};

	inline static std::vector<EngineStructs::Enum> customEnums{};

	inline static std::unordered_map<std::string, EngineStructs::Struct> overridingStructMembers{};

	inline static std::vector<Offset> offsets{};

	static bool generateStructOrClass(UStruct * object, std::vector<EngineStructs::Struct> & data);

	static bool generateEnum(const UEnum* object, std::vector<EngineStructs::Enum>& data);

	static bool generateFunctions(const UStruct* object, std::vector<EngineStructs::Function>& data);

	static bool RUNAddMemberToMemberArray(EngineStructs::Struct & eStruct, const EngineStructs::Member& member);

	static void cookMemberArray(EngineStructs::Struct & eStruct);

	static EngineStructs::Struct* findPackageStruct(const std::string& fullName);

	static int findLevelActorsOffset(const EngineStructs::Struct& level, const UClass* actorClass);

	static void addLevelActorsMember();

public:
	EngineCore();

	static bool initSuccess();

	static void cacheFNames(int64_t& finishedNames, int64_t& totalNames, CopyStatus& status);
	static void generatePackages(int64_t& finishedPackages, int64_t& totalPackages, CopyStatus& status);

	static std::vector<EngineStructs::Package>& getPackages();
	static const ObjectInfo* getInfoOfObject(const std::string& CName);
	static const std::vector<std::string>& getAllUnknownTypes();
	static void overrideStruct(EngineStructs::Struct & eStruct);

	static void createStruct(const EngineStructs::Struct& eStruct);

	static void createEnum(const EngineStructs::Enum& eEnum);

	static void overrideStructMembers(const EngineStructs::Struct& eStruct);

	static void finishPackages();
	static void runtimeOverrideStructMembers(EngineStructs::Struct * eStruct, const std::vector<EngineStructs::Member>& members);

	static void saveToDisk(int& progressDone, int& totalProgress);

	static bool loadProject(const std::string& filepath, int& progressDone, int& totalProgress);

	static void generateStructDefinitionsFile();

	static std::string FNameToString(FName name);

	static uint64_t getOffsetAddress(const Offset& offset);

	static Offset getOffsetForName(const std::string& name);

	static uint64_t findGNames();

	static std::vector<Offset> getOffsets();

	static void replaceOffsets(const std::vector<Offset>& newOffsets);

	static bool generateFNameFile(int& progressDone, int& totalProgress);
};
