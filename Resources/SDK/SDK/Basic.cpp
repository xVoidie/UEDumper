#include "../SDK.h"
#include "Offsets.h"

#include <cstring>
#include <string>

extern "C" __declspec(dllimport) void* __stdcall GetModuleHandleW(const wchar_t* moduleName);

namespace
{
	constexpr int maximumOuterDepth = 64;
	constexpr int maximumSuperDepth = 256;
	constexpr int maximumNameLength = 4095;
	constexpr int legacyElementsPerChunk = 0x4000;
	constexpr int legacyNameLength = 1024;

	uintptr_t ImageBase()
	{
		static const auto imageBase = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));

		return imageBase;
	}

	template <typename T>
	T Read(const uintptr_t address)
	{
		T value{};
		std::memcpy(&value, reinterpret_cast<const void*>(address), sizeof(T));

		return value;
	}

	template <typename T>
	T ReadMember(const void* object, const int offset)
	{
		return Read<T>(reinterpret_cast<uintptr_t>(object) + offset);
	}

	uintptr_t ObjectList()
	{
		const uintptr_t objectArray = ImageBase() + Offsets::GObjects;

		if (Offsets::ObjectArray::InlineChunks)
			return objectArray + Offsets::ObjectArray::ObjectsOffset;

		return Read<uintptr_t>(objectArray + Offsets::ObjectArray::ObjectsOffset) ^ Offsets::ObjectArray::PointerXorKey;
	}

	uintptr_t ObjectItem(const int32_t index)
	{
		using namespace Offsets::ObjectArray;

		const uintptr_t list = ObjectList();

		if (!Chunked)
			return list + static_cast<uintptr_t>(index) * ItemStride;

		const auto chunk = Read<uintptr_t>(list + sizeof(uintptr_t) * (index / ElementsPerChunk));
		if (!chunk)
			return 0;

		return chunk + ChunkPadding + static_cast<uintptr_t>(index % ElementsPerChunk) * ItemStride;
	}

	uintptr_t DecodeObjectItem(const uintptr_t item)
	{
		using namespace Offsets::ObjectArray;

		if (!PackedItems)
			return Read<uintptr_t>(item + ObjectPointerOffset);

		const auto flagsAndReferenceCount = Read<uint64_t>(item);
		const auto objectPointerLow = Read<uint32_t>(item + 8);
		const uint64_t objectPointerHigh = (flagsAndReferenceCount >> 32) & 0x1FFF;

		return static_cast<uintptr_t>(objectPointerHigh << 35 | static_cast<uint64_t>(objectPointerLow) << 3);
	}

	void AppendUtf8(std::string& text, const uint32_t codePoint)
	{
		if (codePoint < 0x80)
		{
			text += static_cast<char>(codePoint);
		}
		else if (codePoint < 0x800)
		{
			text += static_cast<char>(0xC0 | (codePoint >> 6));
			text += static_cast<char>(0x80 | (codePoint & 0x3F));
		}
		else if (codePoint < 0x10000)
		{
			text += static_cast<char>(0xE0 | (codePoint >> 12));
			text += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
			text += static_cast<char>(0x80 | (codePoint & 0x3F));
		}
		else
		{
			text += static_cast<char>(0xF0 | (codePoint >> 18));
			text += static_cast<char>(0x80 | ((codePoint >> 12) & 0x3F));
			text += static_cast<char>(0x80 | ((codePoint >> 6) & 0x3F));
			text += static_cast<char>(0x80 | (codePoint & 0x3F));
		}
	}

	std::string ReadWideName(const char16_t* wideText, const int length)
	{
		std::string text;
		text.reserve(static_cast<size_t>(length));

		for (int index = 0; index < length; index++)
		{
			uint32_t codePoint = wideText[index];

			const bool isHighSurrogate = codePoint >= 0xD800 && codePoint <= 0xDBFF;

			if (isHighSurrogate && index + 1 < length)
			{
				const uint32_t lowSurrogate = wideText[index + 1];

				if (lowSurrogate >= 0xDC00 && lowSurrogate <= 0xDFFF)
				{
					codePoint = 0x10000 + ((codePoint - 0xD800) << 10) + (lowSurrogate - 0xDC00);
					index++;
				}
			}

			AppendUtf8(text, codePoint);
		}

		return text;
	}

	std::string ReadPoolName(const uint32_t index)
	{
		using namespace Offsets::NamePool;

		const uintptr_t namePool = ImageBase() + Offsets::GNames;
		const uint32_t blockIndex = index >> BlockBits;
		const uint32_t slotIndex = index & ((1u << BlockBits) - 1);

		const auto block = Read<uintptr_t>(namePool + BlocksOffset + sizeof(uintptr_t) * blockIndex);
		if (!block)
			return {};

		const uintptr_t entry = block + static_cast<uintptr_t>(slotIndex) * EntryStride + EntryHeaderOffset;

		const auto header = Read<uint16_t>(entry);
		const bool isWide = (header & 1) != 0;
		const int length = header >> LengthShift;

		if (length <= 0 || length > maximumNameLength)
			return {};

		if (isWide)
			return ReadWideName(reinterpret_cast<const char16_t*>(entry + sizeof(header)), length);

		return std::string(reinterpret_cast<const char*>(entry + sizeof(header)), static_cast<size_t>(length));
	}

	std::string ReadLegacyName(const uint32_t index)
	{
		using namespace Offsets::NamePool;

		const uintptr_t arrayAddress = ImageBase() + Offsets::GNames + LegacyChunksOffset;

		uintptr_t entries = 0;
		uint32_t entryIndex = index;

		if (PoolKind == Kind::LegacyFlat)
		{
			entries = Read<uintptr_t>(arrayAddress);
		}
		else
		{
			const uintptr_t chunkTable = PoolKind == Kind::LegacyChunkTable ? Read<uintptr_t>(arrayAddress) : arrayAddress;
			if (!chunkTable)
				return {};

			entries = Read<uintptr_t>(chunkTable + sizeof(uintptr_t) * (index / legacyElementsPerChunk));
			entryIndex = index % legacyElementsPerChunk;
		}

		if (!entries)
			return {};

		const auto entry = Read<uintptr_t>(entries + sizeof(uintptr_t) * entryIndex);
		if (!entry)
			return {};

		const auto* name = reinterpret_cast<const char*>(entry + LegacyNameOffset);

		return std::string(name, strnlen(name, legacyNameLength));
	}
}

std::string FName::ToString() const
{
	constexpr bool isPool = Offsets::NamePool::PoolKind == Offsets::NamePool::Kind::Pool;
	constexpr bool usesDisplayIndex = !isPool && Offsets::Name::DisplayIndex >= 0;
	constexpr int indexOffset = usesDisplayIndex ? Offsets::Name::DisplayIndex : Offsets::Name::ComparisonIndex;

	const auto index = ReadMember<uint32_t>(this, indexOffset);

	auto text = isPool ? ReadPoolName(index) : ReadLegacyName(index);

	if (Offsets::Name::Number >= 0)
	{
		const auto number = ReadMember<int32_t>(this, Offsets::Name::Number);

		if (number > 0)
			text += "_" + std::to_string(number - 1);
	}

	return text;
}

int32_t UObject::ObjectCount()
{
	return Read<int32_t>(ImageBase() + Offsets::GObjects + Offsets::ObjectArray::NumElementsOffset);
}

UObject* UObject::ObjectAt(const int32_t index)
{
	if (index < 0 || index >= ObjectCount())
		return nullptr;

	const auto item = ObjectItem(index);
	if (!item)
		return nullptr;

	return reinterpret_cast<UObject*>(DecodeObjectItem(item));
}

UObject* UObject::FindObjectByPath(const std::string& pathName)
{
	const auto nameStart = pathName.find_last_of('.');
	const auto objectName = nameStart == std::string::npos ? pathName : pathName.substr(nameStart + 1);

	const int32_t objectCount = ObjectCount();

	for (int32_t index = 0; index < objectCount; index++)
	{
		auto* object = ObjectAt(index);
		if (!object || object->GetName() != objectName)
			continue;

		if (object->GetPathName() == pathName)
			return object;
	}

	return nullptr;
}

std::string UObject::GetName() const
{
	return reinterpret_cast<const FName*>(reinterpret_cast<uintptr_t>(this) + Offsets::Object::Name)->ToString();
}

std::string UObject::GetPathName() const
{
	std::string path = GetName();

	auto outer = ReadMember<const UObject*>(this, Offsets::Object::Outer);

	for (int depth = 0; outer && depth < maximumOuterDepth; depth++)
	{
		path = outer->GetName() + "." + path;
		outer = ReadMember<const UObject*>(outer, Offsets::Object::Outer);
	}

	return path;
}

bool UObject::IsA(const UClass* baseClass) const
{
	auto currentClass = ReadMember<const void*>(this, Offsets::Object::Class);

	for (int depth = 0; currentClass && depth < maximumSuperDepth; depth++)
	{
		if (currentClass == baseClass)
			return true;

		currentClass = ReadMember<const void*>(currentClass, Offsets::Struct::SuperStruct);
	}

	return false;
}

void UObject::ProcessEvent(UFunction* function, void* parameters) const
{
	if (Offsets::ProcessEventIndex < 0 || !function)
		return;

	using ProcessEventFunction = void (*)(const UObject*, UFunction*, void*);

	const auto* vtable = *reinterpret_cast<ProcessEventFunction const* const*>(this);

	vtable[Offsets::ProcessEventIndex](this, function, parameters);
}
