#include "Engine/Core/ObjectsManager.hpp"

#include "Engine/Core/EngineCore.hpp"
#include "Engine/Unreal/UnrealClasses.hpp"
#include "Common/Logger.hpp"
#include "Memory/Memory.hpp"

ObjectsManager::UObjectManager ObjectsManager::gUObjectManager{};

#if UE_VERSION >= UE_4_25
ObjectsManager::FFieldManager ObjectsManager::gFFieldManager{};
#endif

void ObjectsManager::verifyUBigObjectSize(UObjectManager::UBigObject* bigObjectPtr, int requiredSize)
{
	if (requiredSize > UOBJECT_MAX_SIZE)
	{
		Logger::log(LogLevel::Warning, "OBJECTSMANAGER",
		            "HARD ERROR! A UObject tried to access more space (%d) than it can have max (%d). Try increasing UOBJECT_MAX_SIZE", requiredSize, UOBJECT_MAX_SIZE);
		errorReason = Logger::getLastLogMessage();
		STOP_OPERATION();
		return;
	}

	if (bigObjectPtr->readSize < requiredSize)
	{
		void* UObjectGamePtr = *reinterpret_cast<void**>(bigObjectPtr->object);

		Memory::read(UObjectGamePtr, &bigObjectPtr->object, requiredSize);

		*reinterpret_cast<void**>(bigObjectPtr->object) = UObjectGamePtr;

		bigObjectPtr->readSize = requiredSize;
	}
}

uint64_t ObjectsManager::getUObjectPtrByIndex(int index)
{
	if (index > gUObjectManager.UObjectArray.NumElements)
	{
		Logger::log(LogLevel::Error, "OBJECTSMANAGER",
		            "HARD ERROR: getUObjectPtrByIndex requested index %d which is out of range (max: %d)! Are you out of the SDK generation?", index, gUObjectManager.UObjectArray.NumElements);
		errorReason = Logger::getLastLogMessage();
		STOP_OPERATION();
		return 0;
	}

	return *reinterpret_cast<uint64_t*>(gUObjectManager.pGObjectPtrArray + (index * FUOBJECTITEM_SIZE) + FUOBJECTITEM_OBJECTPTR_OFFSET);
}

void ObjectsManager::STOP_OPERATION()
{
	Logger::log(LogLevel::Error, "OBJECTSMANAGER",
	            " -- OPERATION STOP CALLED --");
	puts(" -- OPERATION STOP CALLED --");
#ifdef _DEBUG
	DebugBreak();
#endif
	_STOP_OPERATION = true;
}

ObjectsManager::ObjectsManager()
{
	const auto UObjectAddr = EngineCore::getOffsetAddress(EngineCore::getOffsetForName("OFFSET_GOBJECTS"));
	if (!UObjectAddr)
	{
		Logger::log(LogLevel::Error, "OBJECTSMANAGER", "GObject address offset not found / invalid!");
		errorReason = "GObject address offset not found / invalid!";
		STOP_OPERATION();
		return;
	}

	gUObjectManager.UObjectArray = Memory::read<TypeUObjectArray>(UObjectAddr);

#if GOBJECTS_XOR_ECRYPTION_KEY
	gUObjectManager.UObjectArray.Objects = reinterpret_cast<FUObjectItem**>((decryptPointer(reinterpret_cast<uint64_t>(gUObjectManager.UObjectArray.Objects))));
#endif

	Logger::log(LogLevel::Info, "OBJECTSMANAGER", "TUObject -> 0x%p", gUObjectManager.UObjectArray.Objects);
	Logger::log(LogLevel::Info, "OBJECTSMANAGER", "TUObject elements: %d", gUObjectManager.UObjectArray.NumElements);

	if (!gUObjectManager.UObjectArray.Objects)
	{
		Logger::log(LogLevel::Error, "OBJECTSMANAGER", "TUObject pointer is invalid!");
		errorReason = "TUObject pointer is invalid! This means the OFFSET_GOBJECTS offset is wrong. Please set the right offset in Offsets.h";
		STOP_OPERATION();
		return;
	}

	if (gUObjectManager.UObjectArray.NumElements < 100 || gUObjectManager.UObjectArray.NumElements > 50000000)
	{
		Logger::log(LogLevel::Error, "OBJECTSMANAGER", "TUobject elements are invalid!");
		errorReason = "TUobject elements are invalid! This means the OFFSET_GOBJECTS offset is wrong. The log below shows how many elements the dumper found.";
		STOP_OPERATION();
		return;
	}

#if UE_VERSION >= UE_4_25

	gFFieldManager.pFFieldArray = reinterpret_cast<uint64_t>(calloc(1, FFIELD_CT * UOBJECT_MAX_SIZE));

	if (!gFFieldManager.pFFieldArray)
	{
		Logger::log(LogLevel::Error, "OBJECTSMANAGER", "Could not allocate bytes for the FFields! Is FFIELD_CT too large?");
		errorReason = Logger::getLastLogMessage();
		STOP_OPERATION();
		return;
	}
	Logger::log(LogLevel::Info, "OBJECTSMANAGER", "Allocated %llX bytes for FFields cache", FFIELD_CT * UOBJECT_MAX_SIZE);

	gFFieldManager.pFFieldClassArray = reinterpret_cast<uint64_t>(calloc(1, FFIELD_CLASSES_CT * sizeof(FFieldClass)));

	if (!gFFieldManager.pFFieldClassArray)
	{
		Logger::log(LogLevel::Error, "OBJECTSMANAGER", "Could not allocate bytes for the FFieldClasses! Is FFIELD_CLASSES_CT too large?");
		errorReason = Logger::getLastLogMessage();
		STOP_OPERATION();
		return;
	}
	Logger::log(LogLevel::Info, "OBJECTSMANAGER", "Allocated %llX bytes for FFieldClass cache", FFIELD_CLASSES_CT * sizeof(FFieldClass));

#endif
}

bool ObjectsManager::CRITICAL_STOP_CALLED()
{
	return _STOP_OPERATION;
}

void ObjectsManager::resolvedStop()
{
	_STOP_OPERATION = false;
}

std::string ObjectsManager::getErrorMessage()
{
	return errorReason;
}

void ObjectsManager::copyGObjectPtrs(int64_t& finishedBytes, int64_t& totalBytes, CopyStatus& status)
{
	status = CS_busy;
	finishedBytes = 0;
	totalBytes = gUObjectManager.UObjectArray.NumElements * FUOBJECTITEM_SIZE;
	gUObjectManager.pGObjectPtrArray = reinterpret_cast<uint64_t>(calloc(1, totalBytes));
	Logger::log(LogLevel::Info, "OBJECTSMANAGER", "Allocating 0x%p bytes of memory for GObjectPtrArray at 0x%p", totalBytes, gUObjectManager.pGObjectPtrArray);
	if (!gUObjectManager.pGObjectPtrArray)
	{
		status = CS_error;
		Logger::log(LogLevel::Error, "OBJECTSMANAGER", "Failed to allocate memory for GObjectPtrArray!");
		errorReason = Logger::getLastLogMessage();
		STOP_OPERATION();
		return;
	}

#if UE_VERSION < UE_4_20

	const uint64_t objectArrayStart = reinterpret_cast<uint64_t>(gUObjectManager.UObjectArray.Objects);

	while (finishedBytes + 0x100 < totalBytes)
	{
		Memory::read(reinterpret_cast<void*>(objectArrayStart + finishedBytes), reinterpret_cast<void*>(gUObjectManager.pGObjectPtrArray + finishedBytes), 0x100);
		finishedBytes += 0x100;
	}
	const auto reminingBytes = totalBytes - finishedBytes;
	Memory::read(reinterpret_cast<void*>(objectArrayStart + finishedBytes), reinterpret_cast<void*>(gUObjectManager.pGObjectPtrArray + finishedBytes), reminingBytes);
	finishedBytes += reminingBytes;

#else

#if UE_VERSION == UE_4_20
	constexpr auto numElementsPerChunk = 65 * 1024;
#else
	constexpr auto numElementsPerChunk = 64 * 1024;
#endif

	constexpr auto chunkBytesSize = numElementsPerChunk * FUOBJECTITEM_SIZE;

	for (int i = 0; i < gUObjectManager.UObjectArray.NumChunks; i++)
	{
		const auto chunkStart = Memory::read<uint64_t>(reinterpret_cast<uint64_t>(gUObjectManager.UObjectArray.Objects) + (i * 0x8)) + CHUNK_PADDING;

		auto chunkBytesRead = 0;
		printf("chunk %i from %llX to %llX\n", i, chunkStart, chunkStart + chunkBytesSize);

		while (finishedBytes + 0x100 < totalBytes && chunkBytesRead < chunkBytesSize)
		{
			Memory::read(reinterpret_cast<void*>(chunkStart + chunkBytesRead), reinterpret_cast<void*>(gUObjectManager.pGObjectPtrArray + finishedBytes), 0x100);
			chunkBytesRead += 0x100;
			finishedBytes += 0x100;
		}

		if (finishedBytes + 0x100 > totalBytes && totalBytes - finishedBytes > 0)
		{
			const auto reminingBytes = totalBytes - finishedBytes;
			Memory::read(reinterpret_cast<void*>(chunkStart + chunkBytesRead), reinterpret_cast<void*>(gUObjectManager.pGObjectPtrArray + finishedBytes), reminingBytes);
			finishedBytes += reminingBytes;
		}
	}

#endif

	status = CS_success;
	Logger::log(LogLevel::Info, "OBJECTSMANAGER", "Loaded GObjectPtrArray successfully!");
}

void ObjectsManager::copyUBigObjects(int64_t& finishedBytes, int64_t& totalBytes, CopyStatus& status)
{
	status = CS_busy;

	finishedBytes = 0;

	totalBytes = gUObjectManager.UObjectArray.NumElements * sizeof(UObject);
	const auto allocatedBytes = gUObjectManager.UObjectArray.NumElements * sizeof(UObjectManager::UBigObject);

	gUObjectManager.pUBigObjectArray = reinterpret_cast<uint64_t>(calloc(1, allocatedBytes));
	Logger::log(LogLevel::Info, "ENGINECORE", "Allocating 0x%llX bytes of memory for UBigObjectArray at 0x%p", totalBytes, gUObjectManager.pUBigObjectArray);

	if (!gUObjectManager.pUBigObjectArray)
	{
		status = CS_error;

		Logger::log(LogLevel::Error, "ENGINECORE", "Failed to allocate memory for UBigObjectArray!");
		errorReason = Logger::getLastLogMessage();
		STOP_OPERATION();
		return;
	}

	int32_t numInvalidElements = 0;
	for (int32_t i = 0; i < gUObjectManager.UObjectArray.NumElements; i++)
	{
		const uint64_t UObjectAddress = *reinterpret_cast<uint64_t*>(gUObjectManager.pGObjectPtrArray + (i * FUOBJECTITEM_SIZE) + FUOBJECTITEM_OBJECTPTR_OFFSET);

		if (!UObjectAddress)
		{
			Logger::log(LogLevel::Debug, "ENGINECORE", "Could not resolve address for object %d!", i);
			numInvalidElements += 1;
		}
		else
		{
			UObjectManager::UBigObject* newBigObject = reinterpret_cast<UObjectManager::UBigObject*>(gUObjectManager.pUBigObjectArray + i * sizeof(UObjectManager::UBigObject));
			newBigObject->readSize = sizeof(UObject);

			Memory::read(reinterpret_cast<void*>(UObjectAddress), newBigObject->object, newBigObject->readSize);

			*reinterpret_cast<uint64_t*>(newBigObject->object) = UObjectAddress;

			newBigObject->valid = true;

			gUObjectManager.linkedUObjectPtrs.insert(std::pair(UObjectAddress, newBigObject));
		}

		finishedBytes += sizeof(UObject);
	}

	if (numInvalidElements > 0)
	{
		Logger::log(LogLevel::Warning, "ENGINECORE", "Failed to resolve address for %d/%d objects", numInvalidElements, gUObjectManager.UObjectArray.NumElements);
	}

	status = CS_success;
	Logger::log(LogLevel::Info, "ENGINECORE", "Loaded UBigObjectArray successfully!");
}

#if UE_VERSION >= UE_4_25

uint64_t ObjectsManager::cacheFField(uint64_t gamePtr)
{
	if (gFFieldManager.linkedFFieldIndexCount >= gFFieldManager.maxFFieldCacheNum)
	{
		Logger::log(LogLevel::Error, "OBJECTSMANAGER",
		            "HARD ERROR: cacheFField wanted to cache another field but the cache is full! Try increasing FFIELD_CT (currently: %d)", FFIELD_CT);
		errorReason = Logger::getLastLogMessage();
		STOP_OPERATION();
		return 0;
	}
	uint64_t realAddress = gFFieldManager.pFFieldArray + gFFieldManager.linkedFFieldIndexCount * UOBJECT_MAX_SIZE;
	Memory::read(reinterpret_cast<void*>(gamePtr), reinterpret_cast<void*>(realAddress), UOBJECT_MAX_SIZE);
	*reinterpret_cast<uint64_t*>(realAddress) = gamePtr;
	gFFieldManager.linkedFFieldPtrs.insert(std::pair(gamePtr, realAddress));
	gFFieldManager.linkedFFieldIndexCount++;
	return realAddress;
}

FFieldClass* ObjectsManager::getFFieldClass(void* gamePtr)
{
	auto ptr = reinterpret_cast<uint64_t>(gamePtr);
	if (gFFieldManager.linkedFFieldClassPtrs.contains(ptr))
	{
		return reinterpret_cast<FFieldClass*>(gFFieldManager.linkedFFieldClassPtrs[ptr]);
	}

	if (gFFieldManager.linkedFFieldClassIndexCount >= gFFieldManager.maxFFieldClassCacheNum)
	{
		Logger::log(LogLevel::Error, "OBJECTSMANAGER",
		            "HARD ERROR: getFFieldClass wanted to cache another fieldclass but the cache is full! Try increasing FFIELD_CLASSES_CT (currently: %d)", FFIELD_CLASSES_CT);
		errorReason = Logger::getLastLogMessage();
		STOP_OPERATION();
		return nullptr;
	}
	uint64_t realAddress = gFFieldManager.pFFieldClassArray + gFFieldManager.linkedFFieldClassIndexCount * sizeof(FFieldClass);
	Memory::read(gamePtr, reinterpret_cast<void*>(realAddress), sizeof(FFieldClass));
	*reinterpret_cast<uint64_t*>(realAddress) = ptr;
	gFFieldManager.linkedFFieldClassPtrs.insert(std::pair(ptr, realAddress));
	gFFieldManager.linkedFFieldClassIndexCount++;
	return reinterpret_cast<FFieldClass*>(realAddress);
}

#endif

void ObjectsManager::setSDKGenerationDone()
{
	cacheState = CS_RUNTIME;
}
