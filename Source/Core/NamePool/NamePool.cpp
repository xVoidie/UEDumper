#include "Core/NamePool/NamePool.hpp"

#include "Core/Base/Logger.hpp"

#include <array>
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

NamePool::NamePool(const Process& process, const uint64_t address, const NamePoolLayout& layout, const bool casePreservingName) : process(process), address(address), layout(layout), casePreservingName(casePreservingName)
{
}

const std::string& NamePool::Resolve(const uint32_t index)
{
	if (const auto cached = cache.find(index); cached != cache.end())
		return cached->second;

	auto name = layout.IsLegacy() ? ReadLegacyEntry(index) : ReadPoolEntry(index);

	if (decryptor && !name.empty())
		decryptor(name);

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

void NamePool::SetDecryptor(Decryptor newDecryptor)
{
	decryptor = std::move(newDecryptor);
	cache.clear();
}

void NamePool::ClearCache()
{
	cache.clear();
}

std::string NamePool::ReadPoolEntry(const uint32_t index) const
{
	const uint32_t blockIndex = index >> layout.blockBits;
	const uint32_t slotIndex = index & ((1u << layout.blockBits) - 1);

	const auto block = process.Read<uint64_t>(address + layout.blocksOffset + 8ull * blockIndex);
	if (!block)
		return {};

	const uint64_t entry = block + static_cast<uint64_t>(slotIndex) * layout.entryStride + layout.entryHeaderOffset;

	const auto header = process.Read<uint16_t>(entry);
	const bool isWide = (header & 1) != 0;
	const int length = header >> layout.lengthShift;

	if (length > maximumNameLength)
	{
		Logger::Log(
		    LogLevel::Error, "NAMEPOOL",
		    "Name %u claims to be %d characters long. The name pool layout is probably wrong.", index, length);

		return {};
	}

	if (isWide)
	{
		std::u16string wideName(static_cast<size_t>(length), u'\0');
		process.Read(entry + sizeof(header), wideName.data(), wideName.size() * sizeof(char16_t));

		return Utf16ToUtf8(wideName.data(), wideName.size());
	}

	std::string name(static_cast<size_t>(length), '\0');
	process.Read(entry + sizeof(header), name.data(), name.size());

	return name;
}

std::string NamePool::ReadLegacyEntry(const uint32_t index) const
{
	const uint64_t arrayAddress = address + layout.legacyChunksOffset;

	uint64_t entries = 0;
	uint32_t entryIndex = index;

	if (layout.kind == NamePoolKind::LegacyFlat)
	{
		entries = process.Read<uint64_t>(arrayAddress);
	}
	else
	{
		const uint32_t chunkIndex = index / legacyElementsPerChunk;
		entryIndex = index % legacyElementsPerChunk;

		const uint64_t chunkTable = layout.kind == NamePoolKind::LegacyChunkTable ? process.Read<uint64_t>(arrayAddress) : arrayAddress;
		if (!chunkTable)
			return {};

		entries = process.Read<uint64_t>(chunkTable + 8ull * chunkIndex);
	}

	if (!entries)
		return {};

	const auto entry = process.Read<uint64_t>(entries + 8ull * entryIndex);
	if (!entry)
		return {};

	std::array<char, legacyNameLength + 1> name{};
	process.Read(entry + layout.legacyNameOffset, name.data(), legacyNameLength);

	return std::string(name.data(), strnlen(name.data(), legacyNameLength));
}
