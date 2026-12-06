#include "Core/Objects/UEnum.hpp"

#include "Core/Objects/UClass.hpp"

#include <cstring>

namespace
{
	constexpr int32_t maximumEnumEntries = 65536;
}

std::vector<std::pair<std::string, int64_t>> UEnum::Entries() const
{
	std::vector<std::pair<std::string, int64_t>> entries;

	const int namesOffset = engine->Offsets().enumeration.names;

	const auto namesData = ReadPointer(namesOffset);
	const auto namesCount = ReadMember<int32_t>(namesOffset + 8);

	if (!namesData || namesCount <= 0 || namesCount > maximumEnumEntries)
		return entries;

	const auto& nameOffsets = engine->Offsets().name;

	const size_t nameSize = (static_cast<size_t>(nameOffsets.record.size) + 7) & ~size_t{ 7 };
	const size_t entrySize = nameSize + sizeof(int64_t);

	std::vector<uint8_t> entryBytes(entrySize * namesCount);
	engine->GetProcess().Read(namesData, entryBytes.data(), entryBytes.size());

	entries.reserve(namesCount);

	for (int32_t index = 0; index < namesCount; index++)
	{
		const uint8_t* entry = entryBytes.data() + entrySize * index;

		int64_t value = 0;
		std::memcpy(&value, entry + nameSize, sizeof(value));

		entries.emplace_back(engine->Names().ToString(FName::Decode(entry, nameOffsets)), value);
	}

	return entries;
}
