#pragma once

#include "Engine/Core/EngineCore.hpp"
#include "Common/Common.hpp"
#include "Engine/Unreal/UnrealTypes.hpp"
#include "Engine/Core/EngineStructs.hpp"
#include "Common/Logger.hpp"
#include "Memory/Memory.hpp"
#include "Engine/Unreal/UnrealLayout.hpp"
#include "Settings/EngineSettings.hpp"
#define UOBJECT_MAX_SIZE 0x150

#define FFIELD_CT         400000
#define FFIELD_CLASSES_CT 100000

class EngineCore;

class UEnum;
class UStruct;
class UFunction;
class FFieldClass;
class UProperty;

class ObjectsManager
{
public:
	struct FChunkedFixedUObjectArray
	{
		FUObjectItem** Objects;

		FUObjectItem* PreAllocatedObjects;

		int32_t MaxElements;

		int32_t NumElements;

		int32_t MaxChunks;

		int32_t NumChunks;
	};

	typedef FChunkedFixedUObjectArray TypeUObjectArray;

private:
	friend class EngineCore;

	enum CacheState
	{
		CS_SDKGEN = 0,
		CS_RUNTIME = 1,
		CS_MAX = 2
	};

	inline static CacheState cacheState = CS_SDKGEN;

	struct UObjectManager
	{
#pragma pack(push, 1)
		struct UBigObject
		{
			bool valid = false;

			size_t readSize = 0;

			const UnrealLayout::ClassLayout* layout = nullptr;

			char object[UOBJECT_MAX_SIZE];
		};
#pragma pack(pop)

		uint64_t pGObjectPtrArray = 0;

		uint64_t pUBigObjectArray = 0;

		std::unordered_map<uint64_t, UBigObject*> linkedUObjectPtrs{};

		TypeUObjectArray UObjectArray;
	};

	static UObjectManager gUObjectManager;

	struct FFieldManager
	{
		int linkedFFieldIndexCount = 0;
		std::unordered_map<uint64_t, uint64_t> linkedFFieldPtrs{};
		std::unordered_map<uint64_t, const UnrealLayout::ClassLayout*> linkedFFieldLayouts{};

		uint64_t pFFieldArray = 0;

		int64_t maxFFieldCacheNum = FFIELD_CT;

		int linkedFFieldClassIndexCount = 0;
		std::unordered_map<uint64_t, uint64_t> linkedFFieldClassPtrs{};

		uint64_t pFFieldClassArray = 0;

		int64_t maxFFieldClassCacheNum = FFIELD_CLASSES_CT;
	};

	static FFieldManager gFFieldManager;

	static bool loadUBigObject(UObjectManager::UBigObject* bigObjectPtr, uint64_t gamePtr, const UnrealLayout::ClassLayout& layout);
	static void verifyUBigObjectSize(UObjectManager::UBigObject* bigObjectPtr, const UnrealLayout::ClassLayout& layout);
	static uint64_t getUObjectPtrByIndex(int index);

	static void STOP_OPERATION();

	static inline std::string errorReason = "";

	static inline bool _STOP_OPERATION = false;

public:
	ObjectsManager();

	static bool CRITICAL_STOP_CALLED();

	static void resolvedStop();

	static std::string getErrorMessage();
	static void copyGObjectPtrs(int64_t& finishedBytes, int64_t& totalBytes, CopyStatus& status);

	static void copyUBigObjects(int64_t& finishedBytes, int64_t& totalBytes, CopyStatus& status);

	static uint64_t itemObjectPointer(const uint8_t* item, const EngineSettings::ObjectArrayLayout& layout);

	template <typename T>
	static T* getUObjectByIndex(int32_t index)
	{
		if (index > gUObjectManager.UObjectArray.NumElements)
		{
			Logger::log(LogLevel::Error, "OBJECTSMANAGER",
			            "HARD ERROR: getUObjectByIndex requested index %d which is out of range (max: %d)! Are you out of the SDK generation?", index, gUObjectManager.UObjectArray.NumElements);
			errorReason = Logger::getLastLogMessage();
			STOP_OPERATION();
			return nullptr;
		}

		UObjectManager::UBigObject* object = reinterpret_cast<UObjectManager::UBigObject*>(gUObjectManager.pUBigObjectArray + index * sizeof(UObjectManager::UBigObject));

		if (!object->valid)
		{
			Logger::log(LogLevel::Warning, "OBJECTSMANAGER",
			            "WARN: Requested index %d in getUObjectByIndex is marked invalid!", index);
			return nullptr;
		}

		verifyUBigObjectSize(object, T::layout);

		if (CRITICAL_STOP_CALLED())
			return nullptr;

		return reinterpret_cast<T*>(object->object);
	}
	template <typename T>
	static T* getUObject(uint64_t gamePtr)
	{
#ifdef _DEBUG
		if (gamePtr < 0x100)
		{
		}
#endif
		if (!gUObjectManager.linkedUObjectPtrs.contains(gamePtr))
		{
			if (cacheState == CacheState::CS_SDKGEN)
			{
				Logger::log(LogLevel::Error, "OBJECTSMANAGER",
				            "ERROR! Could not find the requested Pointer %llX in the cache!", gamePtr);
				printf("ERROR! Could not find the requested Pointer %llX in the cache!\n", gamePtr);
				return nullptr;
			}
			if (cacheState == CacheState::CS_RUNTIME)
			{
				UObjectManager::UBigObject* bigObject = static_cast<UObjectManager::UBigObject*>(calloc(1, sizeof(UObjectManager::UBigObject)));
				if (bigObject == nullptr)
				{
					Logger::log(LogLevel::Error, "OBJECTSMANAGER",
					            "HARD ERROR! Could not allocate a new bigObject (size %d) for %llX! Not enough ram?", sizeof(UObjectManager::UBigObject), gamePtr);
					errorReason = Logger::getLastLogMessage();
					STOP_OPERATION();
					return nullptr;
				}

				if (!loadUBigObject(bigObject, gamePtr, T::layout))
				{
					free(bigObject);
					return nullptr;
				}

				gUObjectManager.linkedUObjectPtrs.insert(std::pair(gamePtr, bigObject));

				return reinterpret_cast<T*>(bigObject->object);
			}

			return nullptr;
		}
		UObjectManager::UBigObject* bigObject = gUObjectManager.linkedUObjectPtrs[gamePtr];
		verifyUBigObjectSize(bigObject, T::layout);

		if (CRITICAL_STOP_CALLED())
			return nullptr;

		return reinterpret_cast<T*>(bigObject->object);
	}
	template <typename T>
	static T* getUObject(void* gamePtr)
	{
		return getUObject<T>(reinterpret_cast<uint64_t>(gamePtr));
	}

	template <typename T>
	static T readUObject(uint64_t gamePtr)
	{
		T object{};

		UObjectManager::UBigObject bigObject{};
		if (loadUBigObject(&bigObject, gamePtr, T::layout))
			std::memcpy(static_cast<void*>(&object), bigObject.object, sizeof(T));

		return object;
	}
	template <typename T>
	static T* findObject(std::string name, bool raiseHardError = false)
	{
		if (CRITICAL_STOP_CALLED())
			return nullptr;

		if (EngineCore::fullStringCache.contains(name))
		{
			return getUObject<T>(EngineCore::fullStringCache[name]);
		}

		for (int32_t i = 0; i < gUObjectManager.UObjectArray.NumElements; i++)
		{
			auto obj = getUObjectByIndex<T>(i);

			if (CRITICAL_STOP_CALLED())
				return nullptr;

			if (!obj)
				continue;

			auto ptr = getUObjectPtrByIndex(i);

			if (CRITICAL_STOP_CALLED())
				return nullptr;

			std::string cname = obj->getFullName();

			if (cname == name)
			{
				EngineCore::fullStringCache.insert(std::pair(cname, ptr));
				return obj;
			}
		}
		Logger::log(LogLevel::Warning, "OBJECTSMANAGER",
		            "ERROR? Could not find name %s in FindObject!!", name.c_str());
		printf("ERROR? Could not find name %s in FindObject!!\n", name.c_str());
		if (raiseHardError)
		{
			errorReason = Logger::getLastLogMessage();
			STOP_OPERATION();
		}
		return nullptr;
	}

	static uint64_t cacheFField(uint64_t gamePtr, const UnrealLayout::ClassLayout& layout);

	template <typename T>
	static T* getFField(uint64_t gamePtr)
	{
		return reinterpret_cast<T*>(cacheFField(gamePtr, T::layout));
	}

	template <typename T>
	static T* getFField(void* gamePtr)
	{
		return getFField<T>(reinterpret_cast<uint64_t>(gamePtr));
	}

	static FFieldClass* getFFieldClass(void* gamePtr);

	static void setSDKGenerationDone();

	inline static uint64_t decryptPointer(uint64_t ptr)
	{
#if GOBJECTS_XOR_ECRYPTION_KEY
		return ptr ^ GOBJECTS_XOR_ECRYPTION_KEY;
#else
		return ptr;
#endif
	}
};
