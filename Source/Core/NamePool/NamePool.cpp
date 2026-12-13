#include "Core/NamePool/NamePool.hpp"

#include <cstring>

namespace
{
	constexpr int maximumNameLength = 4095;
	constexpr int legacyElementsPerChunk = 0x4000;
	constexpr int legacyNameLength = 1024;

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

	std::string Utf16ToUtf8(const char16_t* wideText, const size_t length)
	{
		std::string text;
		text.reserve(length);

		for (size_t index = 0; index < length; index++)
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
}

NamePool::NamePool(
    const Process& process, const uint64_t address, const NamePoolLayout& layout, const bool casePreservingName, const Decryption* decryption,
    std::shared_ptr<const NameMap> nameMap) : process(process), address(address), layout(layout), casePreservingName(casePreservingName), decryption(decryption), nameMap(std::move(nameMap))
{
}

const std::string& NamePool::Resolve(const uint32_t index)
{
	if (const auto cached = cache.find(index); cached != cache.end())
		return cached->second;

	std::optional<std::string> resolvedName = decryption ? decryption->Resolve(index) : std::nullopt;

	auto name = resolvedName ? std::move(*resolvedName) : layout.IsLegacy() ? ReadLegacyEntry(index)
	                                                                        : ReadPoolEntry(index);

	if (nameMap)
	{
		if (const auto mapped = nameMap->find(name); mapped != nameMap->end())
			name = mapped->second;
	}

	return cache.emplace(index, std::move(name)).first->second;
}

std::string NamePool::ToString(const FName& name)
{
	const uint32_t index = layout.IsLegacy() && casePreservingName ? name.displayIndex : name.comparisonIndex;

	auto text = Resolve(index);

	if (name.number > 0)
		text += "_" + std::to_string(name.number - 1);

	return text;
}

void NamePool::ClearCache()
{
	cache.clear();
}

std::string NamePool::ReadPoolEntry(const uint32_t index) const
{
	const uint32_t blockIndex = index >> layout.blockBits;
	const uint32_t slotIndex = index & ((1u << layout.blockBits) - 1);

	const auto block = ReadPointer(DecryptionPoint::GNamesBlock, address + layout.blocksOffset + 8ull * blockIndex);
	const uint64_t defaultEntry = block ? block + static_cast<uint64_t>(slotIndex) * layout.entryStride + layout.entryHeaderOffset : 0;

	const auto entry = EntryAddress(defaultEntry, index);
	if (!entry)
		return {};

	auto header = process.Read<uint16_t>(entry);

	if (decryption)
		header = static_cast<uint16_t>(decryption->Apply(DecryptionPoint::FNameHeader, header, entry));

	const bool isWide = (header & 1) != 0;
	const int length = header >> layout.lengthShift;

	if (length > maximumNameLength)
		return {};

	std::string bytes(static_cast<size_t>(length) * (isWide ? sizeof(char16_t) : sizeof(char)), '\0');
	process.Read(entry + sizeof(header), bytes.data(), bytes.size());

	bytes = DecryptCharacters(std::move(bytes), isWide);
	bytes = DecryptName(std::move(bytes), index);

	if (!isWide)
		return bytes;

	std::u16string wideName(bytes.size() / sizeof(char16_t), u'\0');
	std::memcpy(wideName.data(), bytes.data(), wideName.size() * sizeof(char16_t));

	return Utf16ToUtf8(wideName.data(), wideName.size());
}

std::string NamePool::ReadLegacyEntry(const uint32_t index) const
{
	const uint64_t arrayAddress = address + layout.legacyChunksOffset;

	uint64_t entries = 0;
	uint32_t entryIndex = index;

	if (layout.kind == NamePoolKind::LegacyFlat)
	{
		entries = ReadPointer(DecryptionPoint::GNamesBlock, arrayAddress);
	}
	else
	{
		const uint32_t chunkIndex = index / legacyElementsPerChunk;
		entryIndex = index % legacyElementsPerChunk;

		const uint64_t chunkTable = layout.kind == NamePoolKind::LegacyChunkTable ? ReadPointer(DecryptionPoint::GNamesBlock, arrayAddress) : arrayAddress;

		if (chunkTable)
			entries = ReadPointer(DecryptionPoint::GNamesBlock, chunkTable + 8ull * chunkIndex);
	}

	const auto defaultEntry = entries ? ReadPointer(DecryptionPoint::GNamesEntry, entries + 8ull * entryIndex) : 0;

	const auto entry = EntryAddress(defaultEntry, index);
	if (!entry)
		return {};

	std::string name(legacyNameLength, '\0');
	process.Read(entry + layout.legacyNameOffset, name.data(), name.size());

	name = DecryptCharacters(std::move(name), false);
	name = DecryptName(std::move(name), index);
	name.resize(strnlen(name.data(), name.size()));

	return name;
}

uint64_t NamePool::ReadPointer(const DecryptionPoint point, const uint64_t pointerAddress) const
{
	const auto pointer = process.Read<uint64_t>(pointerAddress);

	return decryption ? decryption->Apply(point, pointer, pointerAddress) : pointer;
}

uint64_t NamePool::EntryAddress(const uint64_t defaultEntry, const uint32_t index) const
{
	return decryption ? decryption->Apply(DecryptionPoint::GNamesEntryAddress, defaultEntry, index) : defaultEntry;
}

std::string NamePool::DecryptCharacters(std::string bytes, const bool wide) const
{
	if (!decryption || !decryption->HasCharacterHook())
		return bytes;

	const size_t characterSize = wide ? sizeof(char16_t) : sizeof(char);
	const size_t length = bytes.size() / characterSize;

	std::vector<uint64_t> characters(length);

	for (size_t position = 0; position < length; position++)
		std::memcpy(&characters[position], bytes.data() + position * characterSize, characterSize);

	decryption->ApplyCharacters(characters, wide);

	for (size_t position = 0; position < length; position++)
		std::memcpy(bytes.data() + position * characterSize, &characters[position], characterSize);

	return bytes;
}

std::string NamePool::DecryptName(std::string bytes, const uint32_t index) const
{
	if (!decryption || !decryption->HasNameHook())
		return bytes;

	return decryption->ApplyName(std::move(bytes), index);
}
