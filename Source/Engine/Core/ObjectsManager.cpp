#include "Engine/Core/ObjectsManager.hpp"

#include "Engine/Core/EngineCore.hpp"
#include "Engine/Unreal/UnrealClasses.hpp"
#include "Common/Logger.hpp"
#include "Memory/Memory.hpp"
#include "Settings/EngineSettings.hpp"

#include <array>

ObjectsManager::UObjectManager ObjectsManager::gUObjectManager{};

ObjectsManager::FFieldManager ObjectsManager::gFFieldManager{};

namespace
{
	bool layoutFits(const UnrealLayout::ClassLayout& layout)
	{
		return layout.game.size <= UOBJECT_MAX_SIZE && layout.localSize <= UOBJECT_MAX_SIZE;
	}

	void transcodeFromGame(const UnrealLayout::ClassLayout& layout, const uint64_t gamePtr, uint8_t* localObject)
	{
		std::array<uint8_t, UOBJECT_MAX_SIZE> gameBytes{};
		Memory::read(reinterpret_cast<void*>(gamePtr), gameBytes.data(), layout.game.size);

		UnrealLayout::transcode(layout, gameBytes.data(), layout.game.size, localObject);

		*reinterpret_cast<uint64_t*>(localObject) = gamePtr;
	}
}

bool ObjectsManager::loadUBigObject(UObjectManager::UBigObject* bigObjectPtr, const uint64_t gamePtr, const UnrealLayout::ClassLayout& layout)
{
	if (!layoutFits(layout))
	{
		Logger::log(LogLevel::Warning, "OBJECTSMANAGER",
		            "HARD ERROR! A UObject tried to access more space (%d) than it can have max (%d). Try increasing UOBJECT_MAX_SIZE", std::max(layout.game.size, layout.localSize), UOBJECT_MAX_SIZE);
		errorReason = Logger::getLastLogMessage();
		STOP_OPERATION();
		return false;
	}

	transcodeFromGame(layout, gamePtr, reinterpret_cast<uint8_t*>(bigObjectPtr->object));

	bigObjectPtr->readSize = layout.game.size;
	bigObjectPtr->layout = &layout;

	return true;
}

void ObjectsManager::verifyUBigObjectSize(UObjectManager::UBigObject* bigObjectPtr, const UnrealLayout::ClassLayout& layout)
{
	if (bigObjectPtr->layout && bigObjectPtr->layout->includes(layout))
		return;

	const auto gamePtr = *reinterpret_cast<uint64_t*>(bigObjectPtr->object);

	loadUBigObject(bigObjectPtr, gamePtr, layout);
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

	const auto& arrayLayout = EngineSettings::_OBJECT_ARRAY_LAYOUT;
	const auto item = reinterpret_cast<const uint8_t*>(gUObjectManager.pGObjectPtrArray + static_cast<uint64_t>(index) * arrayLayout.itemStride);

	return itemObjectPointer(item, arrayLayout);
}

uint64_t ObjectsManager::itemObjectPointer(const uint8_t* item, const EngineSettings::ObjectArrayLayout& layout)
{
	if (layout.packedItems)
	{
		uint64_t flagsAndReferenceCount = 0;
		uint32_t objectPointerLow = 0;

		std::memcpy(&flagsAndReferenceCount, item, sizeof(flagsAndReferenceCount));
		std::memcpy(&objectPointerLow, item + 8, sizeof(objectPointerLow));

		const uint64_t objectPointerHigh = (flagsAndReferenceCount >> 32) & 0x1FFF;

		return objectPointerHigh << 35 | static_cast<uint64_t>(objectPointerLow) << 3;
	}

	uint64_t objectPointer = 0;
	std::memcpy(&objectPointer, item + layout.objectPointerOffset, sizeof(objectPointer));

	return objectPointer;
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

	const auto& arrayLayout = EngineSettings::_OBJECT_ARRAY_LAYOUT;

	gUObjectManager.UObjectArray = {};
	gUObjectManager.UObjectArray.Objects = reinterpret_cast<FUObjectItem**>(Memory::read<uint64_t>(UObjectAddr + arrayLayout.objectsOffset));
	gUObjectManager.UObjectArray.MaxElements = Memory::read<int32_t>(UObjectAddr + arrayLayout.maxElementsOffset);
	gUObjectManager.UObjectArray.NumElements = Memory::read<int32_t>(UObjectAddr + arrayLayout.numElementsOffset);

	if (arrayLayout.chunked)
	{
		gUObjectManager.UObjectArray.MaxChunks = Memory::read<int32_t>(UObjectAddr + arrayLayout.maxChunksOffset);
		gUObjectManager.UObjectArray.NumChunks = Memory::read<int32_t>(UObjectAddr + arrayLayout.numChunksOffset);
	}

#if GOBJECTS_XOR_ECRYPTION_KEY
	gUObjectManager.UObjectArray.Objects = reinterpret_cast<FUObjectItem**>((decryptPointer(reinterpret_cast<uint64_t>(gUObjectManager.UObjectArray.Objects))));
#endif

	Logger::log(LogLevel::Info, "OBJECTSMANAGER", "TUObject -> 0x%p", gUObjectManager.UObjectArray.Objects);
	Logger::log(LogLevel::Info, "OBJECTSMANAGER", "TUObject elements: %d", gUObjectManager.UObjectArray.NumElements);

	if (!gUObjectManager.UObjectArray.Objects)
	{
		Logger::log(LogLevel::Error, "OBJECTSMANAGER", "TUObject pointer is invalid!");
		errorReason = "TUObject pointer is invalid! This means the OFFSET_GOBJECTS offset is wrong. Please set the right offset in the engine settings";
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

	if (EngineSettings::_UE_VERSION < UE_4_25)
		return;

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

	const auto& arrayLayout = EngineSettings::_OBJECT_ARRAY_LAYOUT;
	const int64_t objectItemSize = arrayLayout.itemStride;

	totalBytes = gUObjectManager.UObjectArray.NumElements * objectItemSize;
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

	if (!arrayLayout.chunked)
	{
		const uint64_t objectArrayStart = reinterpret_cast<uint64_t>(gUObjectManager.UObjectArray.Objects);

		while (finishedBytes + 0x100 < totalBytes)
		{
			Memory::read(reinterpret_cast<void*>(objectArrayStart + finishedBytes), reinterpret_cast<void*>(gUObjectManager.pGObjectPtrArray + finishedBytes), 0x100);
			finishedBytes += 0x100;
		}
		const auto reminingBytes = totalBytes - finishedBytes;
		Memory::read(reinterpret_cast<void*>(objectArrayStart + finishedBytes), reinterpret_cast<void*>(gUObjectManager.pGObjectPtrArray + finishedBytes), reminingBytes);
		finishedBytes += reminingBytes;

		status = CS_success;
		Logger::log(LogLevel::Info, "OBJECTSMANAGER", "Loaded GObjectPtrArray successfully!");
		return;
	}

	const int64_t numElementsPerChunk = arrayLayout.elementsPerChunk;
	const int64_t chunkBytesSize = numElementsPerChunk * objectItemSize;

	for (int i = 0; i < gUObjectManager.UObjectArray.NumChunks; i++)
	{
		const auto chunkStart = Memory::read<uint64_t>(reinterpret_cast<uint64_t>(gUObjectManager.UObjectArray.Objects) + (i * 0x8)) + CHUNK_PADDING;

		int64_t chunkBytesRead = 0;
		printf("chunk %i from %llX to %llX\n", i, static_cast<unsigned long long>(chunkStart), static_cast<unsigned long long>(chunkStart + chunkBytesSize));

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

	status = CS_success;
	Logger::log(LogLevel::Info, "OBJECTSMANAGER", "Loaded GObjectPtrArray successfully!");
}

void ObjectsManager::copyUBigObjects(int64_t& finishedBytes, int64_t& totalBytes, CopyStatus& status)
{
	status = CS_busy;

	finishedBytes = 0;

	const auto& objectLayout = UObject::layout;

	totalBytes = gUObjectManager.UObjectArray.NumElements * static_cast<int64_t>(objectLayout.game.size);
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

	const auto& arrayLayout = EngineSettings::_OBJECT_ARRAY_LAYOUT;

	int32_t numInvalidElements = 0;
	for (int32_t i = 0; i < gUObjectManager.UObjectArray.NumElements; i++)
	{
		const auto item = reinterpret_cast<const uint8_t*>(gUObjectManager.pGObjectPtrArray + static_cast<uint64_t>(i) * arrayLayout.itemStride);
		const uint64_t UObjectAddress = itemObjectPointer(item, arrayLayout);

		if (!UObjectAddress)
		{
			Logger::log(LogLevel::Debug, "ENGINECORE", "Could not resolve address for object %d!", i);
			numInvalidElements += 1;
		}
		else
		{
			UObjectManager::UBigObject* newBigObject = reinterpret_cast<UObjectManager::UBigObject*>(gUObjectManager.pUBigObjectArray + i * sizeof(UObjectManager::UBigObject));

			if (!loadUBigObject(newBigObject, UObjectAddress, objectLayout))
			{
				status = CS_error;
				return;
			}

			newBigObject->valid = true;

			gUObjectManager.linkedUObjectPtrs.insert(std::pair(UObjectAddress, newBigObject));
		}

		finishedBytes += objectLayout.game.size;
	}

	if (numInvalidElements > 0)
	{
		Logger::log(LogLevel::Warning, "ENGINECORE", "Failed to resolve address for %d/%d objects", numInvalidElements, gUObjectManager.UObjectArray.NumElements);
	}

	status = CS_success;
	Logger::log(LogLevel::Info, "ENGINECORE", "Loaded UBigObjectArray successfully!");
}

uint64_t ObjectsManager::cacheFField(uint64_t gamePtr, const UnrealLayout::ClassLayout& layout)
{
	if (!layoutFits(layout))
	{
		Logger::log(LogLevel::Error, "OBJECTSMANAGER", "HARD ERROR! An FField tried to access more space (%d) than it can have max (%d). Try increasing UOBJECT_MAX_SIZE",
		            std::max(layout.game.size, layout.localSize), UOBJECT_MAX_SIZE);
		errorReason = Logger::getLastLogMessage();
		STOP_OPERATION();
		return 0;
	}

	if (const auto cached = gFFieldManager.linkedFFieldPtrs.find(gamePtr); cached != gFFieldManager.linkedFFieldPtrs.end())
	{
		auto& cachedLayout = gFFieldManager.linkedFFieldLayouts[gamePtr];

		if (!cachedLayout || !cachedLayout->includes(layout))
		{
			transcodeFromGame(layout, gamePtr, reinterpret_cast<uint8_t*>(cached->second));
			cachedLayout = &layout;
		}

		return cached->second;
	}

	if (gFFieldManager.linkedFFieldIndexCount >= gFFieldManager.maxFFieldCacheNum)
	{
		Logger::log(LogLevel::Error, "OBJECTSMANAGER",
		            "HARD ERROR: cacheFField wanted to cache another field but the cache is full! Try increasing FFIELD_CT (currently: %d)", FFIELD_CT);
		errorReason = Logger::getLastLogMessage();
		STOP_OPERATION();
		return 0;
	}
	uint64_t realAddress = gFFieldManager.pFFieldArray + gFFieldManager.linkedFFieldIndexCount * UOBJECT_MAX_SIZE;
	transcodeFromGame(layout, gamePtr, reinterpret_cast<uint8_t*>(realAddress));
	gFFieldManager.linkedFFieldPtrs.insert(std::pair(gamePtr, realAddress));
	gFFieldManager.linkedFFieldLayouts.insert(std::pair(gamePtr, &layout));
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

	const auto& layout = FFieldClass::layout;

	std::array<uint8_t, UOBJECT_MAX_SIZE> gameBytes{};
	Memory::read(gamePtr, gameBytes.data(), std::min<int>(layout.game.size, UOBJECT_MAX_SIZE));

	uint64_t realAddress = gFFieldManager.pFFieldClassArray + gFFieldManager.linkedFFieldClassIndexCount * sizeof(FFieldClass);
	UnrealLayout::transcode(layout, gameBytes.data(), layout.game.size, reinterpret_cast<uint8_t*>(realAddress));
	gFFieldManager.linkedFFieldClassPtrs.insert(std::pair(ptr, realAddress));
	gFFieldManager.linkedFFieldClassIndexCount++;
	return reinterpret_cast<FFieldClass*>(realAddress);
}

void ObjectsManager::setSDKGenerationDone()
{
	cacheState = CS_RUNTIME;
}
