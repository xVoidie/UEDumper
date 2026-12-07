#include "Core/Detection/OffsetFinder.hpp"

#include "Core/Detection/NamePoolDetection.hpp"
#include "Core/Detection/ObjectArrayDetection.hpp"
#include "Core/Detection/PointerValidation.hpp"
#include "Core/Engine/Engine.hpp"
#include "Core/NamePool/NamePool.hpp"
#include "Core/ObjectArray/ObjectArray.hpp"
#include "Core/Objects/UClass.hpp"
#include "Core/System/PatternScanner.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <format>
#include <functional>
#include <iterator>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

namespace
{
	constexpr std::array<std::string_view, 11> nameAnchors{
		"ERROR_NAME_SIZE_EXCEEDED",
		"AppendString",
		"FName::AppendString",
		"Default__",
		"ForwardShadingQuality_",
		"AnimBoneCompressionSettings",
		"(BundleName=",
		"InstalledContent",
		"CreateExport",
		"Failed to load Engine class",
		"Failed to load Outer for resource",
	};

	constexpr std::array<std::string_view, 2> worldAnchors{
		"No world was found for object (%s) passed in to UEngine::GetWorldFromContextObject().",
		"r.OneFrameThreadLag",
	};

	constexpr std::array<int, 6> poolBlockOffsets{ 0x00, 0x40, 0x10, 0x08, 0x18, 0x20 };
	constexpr std::array<uint32_t, 9> legacyReachIndices{ 1, 2, 3, 0x4000, 0x8000, 0x10000, 0x20000, 0x40000, 0x80000 };
	constexpr std::array<int, 5> firstObjectNameOffsets{ 0x18, 0x10, 0x1C, 0x20, 0x14 };
	constexpr std::array<int, 2> objectNameOffsets{ 0x18, 0x10 };
	constexpr std::array<int, 2> objectClassOffsets{ 0x10, 0x08 };

	constexpr int32_t maxObjectCount = 0x4000000;
	constexpr int32_t inlineElementsPerChunk = 0x4000;
	constexpr int inlineCountOffset = 0x1000;
	constexpr int maxPoolBlocks = 0x2000;
	constexpr int standardBlocksOffset = 0x10;
	constexpr int sampledObjectCount = 32;
	constexpr int namedObjectCount = 20;
	constexpr int requiredVtableHits = 16;
	constexpr int nameWalkDepth = 3;
	constexpr size_t nameWalkSize = 0x30;
	constexpr uint64_t anchorWindow = 0x400;

	constexpr auto immediateSizes = []
	{
		std::array<int8_t, 256> sizes{};
		sizes.fill(-1);

		for (const uint8_t opcode : { 0x03, 0x0B, 0x13, 0x1B, 0x23, 0x2B, 0x33, 0x3B, 0x39, 0x63, 0x85, 0x87, 0x89, 0x8B, 0x8D, 0xFF })
			sizes[opcode] = 0;

		for (const uint8_t opcode : { 0x80, 0x83, 0xC6 })
			sizes[opcode] = 1;

		for (const uint8_t opcode : { 0x81, 0xC7 })
			sizes[opcode] = 4;

		return sizes;
	}();

	constexpr auto twoByteOpcodes = []
	{
		std::array<bool, 256> opcodes{};

		for (const uint8_t opcode : { 0x10, 0x11, 0x28, 0x29, 0xB6, 0xB7, 0xBE, 0xBF })
			opcodes[opcode] = true;

		return opcodes;
	}();

	bool IsRexPrefix(const uint8_t value)
	{
		return (value & 0xF0) == 0x40;
	}

	template <typename Visit>
	void ForEachRipReference(const PatternScanner::CodeRegion& region, const size_t begin, const size_t end, Visit&& visit)
	{
		const auto& code = region.bytes;
		const size_t limit = std::min(end, code.size());

		for (size_t offset = begin; offset + 6 <= limit; offset++)
		{
			size_t opcodeOffset = offset;

			if (IsRexPrefix(code[offset]))
				opcodeOffset++;
			else if (offset > 0 && IsRexPrefix(code[offset - 1]))
				continue;

			if (opcodeOffset + 6 > code.size())
				continue;

			size_t modrmOffset = opcodeOffset + 1;
			int immediateSize = immediateSizes[code[opcodeOffset]];

			if (code[opcodeOffset] == 0x0F)
			{
				if (!twoByteOpcodes[code[opcodeOffset + 1]])
					continue;

				modrmOffset++;
				immediateSize = 0;
			}

			if (immediateSize < 0 || (code[modrmOffset] & 0xC7) != 0x05)
				continue;

			const size_t instructionEnd = modrmOffset + 5 + static_cast<size_t>(immediateSize);
			if (instructionEnd > code.size())
				continue;

			int32_t displacement = 0;
			std::memcpy(&displacement, code.data() + modrmOffset + 1, sizeof(displacement));

			visit(region.start + offset, region.start + instructionEnd + static_cast<int64_t>(displacement));
		}
	}

	struct ImageRegion
	{
		uint64_t start = 0;
		std::vector<uint8_t> bytes;
		bool writable = false;

		[[nodiscard]] uint64_t End() const { return start + bytes.size(); }
	};

	class ModuleImage
	{
	public:
		explicit ModuleImage(const Process& process) : process(process), scanner(process), base(process.MainModule().baseAddress), end(base + process.MainModule().size)
		{
			for (const auto& region : process.Regions())
			{
				const uint64_t regionStart = std::max(region.baseAddress, base);
				const uint64_t regionEnd = std::min(region.baseAddress + region.size, end);

				const bool isData = region.protection.size() >= 3 && region.protection[0] == 'r' && region.protection[2] != 'x';

				if (regionStart >= regionEnd || !isData)
					continue;

				ImageRegion data{ regionStart, std::vector<uint8_t>(regionEnd - regionStart), region.protection[1] == 'w' };
				process.Read(data.start, data.bytes.data(), data.bytes.size());

				dataRegions.push_back(std::move(data));
			}

			std::ranges::sort(dataRegions, {}, &ImageRegion::start);
		}

		[[nodiscard]] const Process& GetProcess() const { return process; }

		[[nodiscard]] uint64_t Base() const { return base; }

		[[nodiscard]] bool IsInside(const uint64_t address) const { return address >= base && address < end; }

		[[nodiscard]] bool IsHeapPointer(const uint64_t value) const { return PointerValidation::IsPlausiblePointer(value) && !IsInside(value); }

		[[nodiscard]] const std::vector<ImageRegion>& DataRegions() const { return dataRegions; }

		[[nodiscard]] bool IsData(const uint64_t address) const { return DataRegionAt(address, sizeof(uint64_t)) != nullptr; }

		void Read(const uint64_t address, void* buffer, const size_t size) const
		{
			const auto* region = DataRegionAt(address, size);

			if (region)
				std::memcpy(buffer, region->bytes.data() + (address - region->start), size);
			else
				process.Read(address, buffer, size);
		}

		[[nodiscard]] uint64_t ReadPointer(const uint64_t address) const
		{
			uint64_t value = 0;
			Read(address, &value, sizeof(value));

			return value;
		}

		[[nodiscard]] std::unordered_map<uint64_t, int> CountDataReferences() const
		{
			std::unordered_map<uint64_t, int> references;

			for (const auto& region : scanner.CodeRegions())
			{
				ForEachRipReference(region, 0, region.bytes.size(), [&](uint64_t, const uint64_t target)
				                    {
					                    if ((target & 7) == 0 && IsData(target))
						                    references[target]++; });
			}

			return references;
		}

		[[nodiscard]] std::unordered_set<uint64_t> AnchorTargets(const std::span<const std::string_view> anchors) const
		{
			std::unordered_set<uint64_t> stringAddresses;

			for (const auto anchor : anchors)
			{
				const std::vector<uint8_t> narrowText(anchor.begin(), anchor.end());

				std::vector<uint8_t> wideText;

				for (const char character : anchor)
				{
					wideText.push_back(static_cast<uint8_t>(character));
					wideText.push_back(0);
				}

				for (const auto& text : { narrowText, wideText })
				{
					const std::boyer_moore_horspool_searcher searcher(text.begin(), text.end());

					for (const auto& region : dataRegions)
					{
						for (auto found = std::search(region.bytes.begin(), region.bytes.end(), searcher); found != region.bytes.end();
						     found = std::search(found + 1, region.bytes.end(), searcher))
							stringAddresses.insert(region.start + static_cast<uint64_t>(found - region.bytes.begin()));
					}
				}
			}

			std::unordered_set<uint64_t> targets;

			if (stringAddresses.empty())
				return targets;

			const auto functions = scanner.ReadFunctionRanges();

			for (const auto& region : scanner.CodeRegions())
			{
				std::vector<uint64_t> stringReferences;

				ForEachRipReference(region, 0, region.bytes.size(), [&](const uint64_t instruction, const uint64_t target)
				                    {
					                    if (stringAddresses.contains(target))
						                    stringReferences.push_back(instruction); });

				for (const auto reference : stringReferences)
				{
					uint64_t functionStart = reference > region.start + anchorWindow ? reference - anchorWindow : region.start;
					uint64_t functionEnd = reference + anchorWindow;

					const auto function = std::ranges::upper_bound(functions, reference, {}, &PatternScanner::FunctionRange::start);

					if (function != functions.begin() && reference < std::prev(function)->end)
					{
						functionStart = std::prev(function)->start;
						functionEnd = std::prev(function)->end;
					}

					const size_t beginOffset = functionStart > region.start ? functionStart - region.start : 0;
					const size_t endOffset = functionEnd > region.start ? functionEnd - region.start : 0;

					ForEachRipReference(region, beginOffset, endOffset, [&](uint64_t, const uint64_t target)
					                    { targets.insert(target); });
				}
			}

			return targets;
		}

	private:
		[[nodiscard]] const ImageRegion* DataRegionAt(const uint64_t address, const size_t size) const
		{
			const auto next = std::ranges::upper_bound(dataRegions, address, {}, &ImageRegion::start);
			if (next == dataRegions.begin())
				return nullptr;

			const auto& region = *std::prev(next);

			return address < region.End() && size <= region.End() - address ? &region : nullptr;
		}

		const Process& process;
		PatternScanner scanner;
		uint64_t base = 0;
		uint64_t end = 0;
		std::vector<ImageRegion> dataRegions;
	};

	struct NamePoolCandidate
	{
		uint64_t address = 0;
		NamePoolLayout layout;
		int reach = 0;
		int references = 0;
	};

	std::optional<NamePoolLayout> ProbeNamePool(const Process& process, const uint64_t address)
	{
		NamePoolLayout layout;
		std::vector<int> validatedStrides;

		if (NamePoolDetection::DetectNamePool(process, address, layout, validatedStrides))
			return layout;

		layout = NamePoolLayout{};

		if (NamePoolDetection::DetectLegacyNames(process, address, layout))
			return layout;

		return std::nullopt;
	}

	int MeasureReach(const Process& process, const uint64_t address, const NamePoolLayout& layout)
	{
		if (layout.IsLegacy())
		{
			NamePool names(process, address, layout, false);

			return static_cast<int>(std::ranges::count_if(legacyReachIndices, [&](const uint32_t index)
			                                              { return names.Resolve(index).size() >= 2; }));
		}

		int blocks = 0;

		while (blocks < maxPoolBlocks && NamePoolDetection::ResolvePoolName(process, address, layout, static_cast<uint32_t>(blocks) << layout.blockBits))
			blocks++;

		return blocks;
	}

	bool MayHoldNamePool(const ModuleImage& image, const uint64_t address)
	{
		return std::ranges::any_of(poolBlockOffsets, [&](const int offset)
		                           { return image.IsHeapPointer(image.ReadPointer(address + offset)); });
	}

	class NamePoolCandidates
	{
	public:
		explicit NamePoolCandidates(const ModuleImage& image) : image(image) {}

		void Add(const uint64_t address, const int references)
		{
			const auto existing = candidates.find(address);

			if (existing != candidates.end())
			{
				existing->second.references = std::max(existing->second.references, references);
				return;
			}

			if (rejected.contains(address) || !MayHoldNamePool(image, address))
				return;

			const auto layout = ProbeNamePool(image.GetProcess(), address);

			if (!layout)
			{
				rejected.insert(address);
				return;
			}

			candidates.emplace(address, NamePoolCandidate{ address, *layout, MeasureReach(image.GetProcess(), address, *layout), references });
		}

		void AddWithTarget(const uint64_t address, const int references)
		{
			Add(address, references);

			const auto pointed = image.ReadPointer(address);

			if (pointed != address && image.IsData(pointed))
				Add(pointed, references);
		}

		[[nodiscard]] bool Empty() const { return candidates.empty(); }

		[[nodiscard]] std::vector<NamePoolCandidate> Ranked() const
		{
			std::vector<NamePoolCandidate> ranked;

			for (const auto& [address, candidate] : candidates)
				ranked.push_back(candidate);

			std::ranges::sort(ranked, [](const NamePoolCandidate& left, const NamePoolCandidate& right)
			                  {
				                  const bool leftStandard = left.layout.blocksOffset == standardBlocksOffset;
				                  const bool rightStandard = right.layout.blocksOffset == standardBlocksOffset;

				                  return std::tie(left.reach, left.references, leftStandard, right.address) > std::tie(right.reach, right.references, rightStandard, left.address); });

			return ranked;
		}

	private:
		const ModuleImage& image;
		std::unordered_map<uint64_t, NamePoolCandidate> candidates;
		std::unordered_set<uint64_t> rejected;
	};

	bool ReachesNoneEntry(const ModuleImage& image, uint64_t node)
	{
		for (int depth = 0; depth < nameWalkDepth; depth++)
		{
			if (!PointerValidation::IsPlausiblePointer(node))
				return false;

			std::array<char, nameWalkSize> head{};
			image.Read(node, head.data(), head.size());

			if (std::string_view(head.data(), head.size()).find("None") != std::string_view::npos)
				return true;

			std::memcpy(&node, head.data(), sizeof(node));
		}

		return false;
	}

	std::pair<std::vector<NamePoolCandidate>, std::string> SearchNamePools(const ModuleImage& image, const std::unordered_map<uint64_t, int>& references)
	{
		NamePoolCandidates candidates(image);

		for (const auto& [target, count] : references)
			candidates.AddWithTarget(target, count);

		if (!candidates.Empty())
			return { candidates.Ranked(), "code references" };

		for (const auto target : image.AnchorTargets(nameAnchors))
		{
			if (image.IsData(target))
				candidates.AddWithTarget(target, 0);
		}

		if (!candidates.Empty())
			return { candidates.Ranked(), "string references" };

		for (const auto& region : image.DataRegions())
		{
			if (!region.writable)
				continue;

			for (size_t offset = 0; offset + sizeof(uint64_t) <= region.bytes.size(); offset += sizeof(uint64_t))
			{
				uint64_t value = 0;
				std::memcpy(&value, region.bytes.data() + offset, sizeof(value));

				if (!ReachesNoneEntry(image, value))
					continue;

				for (const int blocksOffset : poolBlockOffsets)
				{
					if (offset >= static_cast<size_t>(blocksOffset))
						candidates.Add(region.start + offset - blocksOffset, 0);
				}
			}
		}

		return { candidates.Ranked(), "a scan of the module's data" };
	}

	bool IsPlausibleName(const std::string& name)
	{
		return name.size() >= 2 && name.size() <= 64 && name != "None" && std::ranges::all_of(name, [](const unsigned char character)
		                                                                                      { return character >= 0x20 && character < 0x7F; });
	}

	std::string ObjectName(const Process& process, NamePool& names, const uint64_t objectAddress, const std::span<const int> nameOffsets)
	{
		if (!PointerValidation::IsPlausiblePointer(objectAddress))
			return {};

		for (const int nameOffset : nameOffsets)
		{
			const auto comparisonIndex = process.Read<uint32_t>(objectAddress + nameOffset);

			if (comparisonIndex == 0 || comparisonIndex > 0x3FFFFFFF)
				continue;

			const auto& name = names.Resolve(comparisonIndex);

			if (IsPlausibleName(name))
				return name;
		}

		return {};
	}

	bool IsCoreUObjectName(const std::string& name)
	{
		return name == "CoreUObject" || name == "/Script/CoreUObject";
	}

	bool IsCoreUObjectPackage(const Process& process, NamePool& names, const uint64_t objectAddress)
	{
		if (!IsCoreUObjectName(ObjectName(process, names, objectAddress, firstObjectNameOffsets)))
			return false;

		return std::ranges::any_of(objectClassOffsets, [&](const int classOffset)
		                           { return ObjectName(process, names, process.Read<uint64_t>(objectAddress + classOffset), firstObjectNameOffsets) == "Package"; });
	}

	bool HasCountHeader(const ModuleImage& image, const uint64_t address)
	{
		std::array<int32_t, 8> counts{};
		image.Read(address, counts.data(), sizeof(counts));

		for (size_t index = 2; index + 1 < counts.size(); index++)
		{
			const int32_t first = counts[index];
			const int32_t second = counts[index + 1];

			if ((first > 0 && first <= second && second <= maxObjectCount) || (second > 0 && second <= first && first <= maxObjectCount))
				return true;
		}

		std::array<int32_t, 2> inlineCounts{};
		image.Read(address + inlineCountOffset, inlineCounts.data(), sizeof(inlineCounts));

		const auto [numElements, numChunks] = inlineCounts;

		return numElements > 0 && numElements <= maxObjectCount && numChunks == (numElements + inlineElementsPerChunk - 1) / inlineElementsPerChunk;
	}

	std::optional<ObjectArray> ReadObjectArray(const Process& process, const uint64_t address)
	{
		ObjectArrayLayout layout;

		const auto firstItems = ObjectArrayDetection::DetectArrayHeader(process, address, layout);
		if (!firstItems || !ObjectArrayDetection::DetectItemLayout(process, *firstItems, layout))
			return std::nullopt;

		auto objects = ObjectArray::Read(process, address, layout);
		if (!objects || objects->Count() <= 0)
			return std::nullopt;

		return std::move(*objects);
	}

	std::optional<int> ScoreObjectArray(const Process& process, const uint64_t address, NamePool* names)
	{
		const auto objects = ReadObjectArray(process, address);
		if (!objects)
			return std::nullopt;

		const int sampleCount = std::min(objects->Count(), sampledObjectCount);

		int vtableHits = 0;

		for (int32_t index = 0; index < sampleCount; index++)
		{
			if (ObjectArrayDetection::HasImageVtable(process, objects->ObjectAddress(index)))
				vtableHits++;
		}

		const bool startsWithCoreUObject = names && IsCoreUObjectPackage(process, *names, objects->ObjectAddress(0));

		if (!startsWithCoreUObject && vtableHits < requiredVtableHits)
			return std::nullopt;

		std::unordered_set<std::string> resolvedNames;

		for (int32_t index = 0; names && index < std::min(objects->Count(), namedObjectCount); index++)
		{
			auto name = ObjectName(process, *names, objects->ObjectAddress(index), objectNameOffsets);

			if (!name.empty())
				resolvedNames.insert(std::move(name));
		}

		return (startsWithCoreUObject ? 100000 : 0) + vtableHits * 100 + static_cast<int>(resolvedNames.size());
	}

	std::optional<uint64_t> SearchObjectArray(const ModuleImage& image, const std::unordered_map<uint64_t, int>& references, NamePool* names)
	{
		std::optional<std::pair<int, uint64_t>> best;

		const auto consider = [&](const uint64_t address)
		{
			if (!image.IsHeapPointer(image.ReadPointer(address)) || !HasCountHeader(image, address))
				return;

			const auto score = ScoreObjectArray(image.GetProcess(), address, names);

			if (score && (!best || *score > best->first))
				best = std::pair(*score, address);
		};

		for (const auto& region : image.DataRegions())
		{
			if (!region.writable)
				continue;

			for (uint64_t address = region.start; address + sizeof(uint64_t) <= region.End(); address += sizeof(uint64_t))
				consider(address);
		}

		for (const auto& [target, count] : references)
		{
			const bool scannedAlready = std::ranges::any_of(image.DataRegions(), [target](const ImageRegion& region)
			                                                { return region.writable && target >= region.start && target < region.End(); });

			if (!scannedAlready)
				consider(target);
		}

		if (!best)
			return std::nullopt;

		return best->second;
	}

	uint64_t FirstObject(const Process& process, const uint64_t gObjects, const Decryption* decryption)
	{
		ObjectArrayLayout layout;

		if (!ObjectArrayDetection::DetectObjectArray(process, gObjects, layout))
			return 0;

		const auto objects = ObjectArray::Read(process, gObjects, layout, decryption);

		return objects && objects->Count() > 0 ? objects->ObjectAddress(0) : 0;
	}

	std::optional<NamePool> OpenNamePool(const Process& process, const uint64_t gNames, const Decryption* decryption)
	{
		if (!gNames)
			return std::nullopt;

		const auto layout = ProbeNamePool(process, gNames);
		if (!layout)
			return std::nullopt;

		return NamePool(process, gNames, *layout, false, decryption);
	}

	std::expected<uint64_t, std::string> FindWithHook(const Process& process, const Decryption& decryption, const std::string& name)
	{
		const auto address = decryption.Find(name);
		if (!address)
			return std::unexpected(std::format("the decryption script's Find[\"{}\"] found nothing", name));

		if (!process.IsInsideMainModule(*address))
			return std::unexpected(std::format("the decryption script's Find[\"{}\"] returned 0x{:X}, outside the main module", name, *address));

		return *address;
	}

	void Report(OffsetFinder::GlobalsSearch& search, const ModuleImage& image, const std::string& name, const uint64_t address, const std::string& method)
	{
		search.found.push_back({ name, address - image.Base(), method });
	}
}

OffsetFinder::GlobalsSearch OffsetFinder::FindGlobals(
    const Process& process, const Decryption* decryption, const bool findGNames, const bool findGObjects, const uint64_t knownGNames, const uint64_t knownGObjects)
{
	GlobalsSearch search;

	if (!findGNames && !findGObjects)
		return search;

	const ModuleImage image(process);

	const bool namesFromHook = decryption && decryption->HasFindHook("GNames");
	const bool objectsFromHook = decryption && decryption->HasFindHook("GObjects");
	const bool needsReferences = (findGNames && !namesFromHook) || (findGObjects && !objectsFromHook);

	const auto references = needsReferences ? image.CountDataReferences() : std::unordered_map<uint64_t, int>{};

	uint64_t gNames = knownGNames;
	std::vector<NamePoolCandidate> nameCandidates;
	std::string namesMethod;

	if (findGNames && namesFromHook)
	{
		const auto found = FindWithHook(process, *decryption, "GNames");

		if (found)
			gNames = *found;
		else
			search.failures.push_back("GNames: " + found.error());

		namesMethod = "the decryption script's Find hook";
	}
	else if (findGNames)
	{
		std::tie(nameCandidates, namesMethod) = SearchNamePools(image, references);

		if (nameCandidates.empty())
			search.failures.push_back("GNames: no name pool was found in the main module");
		else
			gNames = nameCandidates.front().address;
	}

	uint64_t gObjects = knownGObjects;

	if (findGObjects && objectsFromHook)
	{
		const auto found = FindWithHook(process, *decryption, "GObjects");

		if (found)
		{
			gObjects = decryption->Apply(DecryptionPoint::GObjectsAddress, *found, *found);
			Report(search, image, "GObjects", *found, "the decryption script's Find hook");
		}
		else
		{
			search.failures.push_back("GObjects: " + found.error());
		}
	}
	else if (findGObjects)
	{
		auto names = OpenNamePool(process, gNames, findGNames && !namesFromHook ? nullptr : decryption);

		const auto found = SearchObjectArray(image, references, names ? &*names : nullptr);

		if (found)
		{
			gObjects = *found;
			Report(search, image, "GObjects", gObjects, "a scan of the module's data");
		}
		else
		{
			search.failures.push_back("GObjects: no object array was found in the main module");
		}
	}

	if (nameCandidates.size() > 1 && gObjects)
	{
		const auto firstObject = FirstObject(process, gObjects, findGObjects && !objectsFromHook ? nullptr : decryption);

		const auto confirmed = std::ranges::find_if(nameCandidates, [&](const NamePoolCandidate& candidate)
		                                            {
			                                            NamePool names(process, candidate.address, candidate.layout, false);
			                                            return IsCoreUObjectName(ObjectName(process, names, firstObject, firstObjectNameOffsets)); });

		if (confirmed != nameCandidates.end())
			gNames = confirmed->address;
	}

	if (findGNames && gNames)
		Report(search, image, "GNames", gNames, namesMethod);

	return search;
}

std::expected<OffsetFinder::FoundOffset, std::string> OffsetFinder::FindGWorld(Engine& engine)
{
	const auto& process = engine.GetProcess();
	const auto* decryption = engine.GetDecryption();

	const ModuleImage image(process);

	if (decryption && decryption->HasFindHook("GWorld"))
	{
		const auto found = FindWithHook(process, *decryption, "GWorld");
		if (!found)
			return std::unexpected(found.error());

		return FoundOffset{ "GWorld", *found - image.Base(), "the decryption script's Find hook" };
	}

	if (decryption && decryption->HasHook(DecryptionPoint::GWorld))
		return std::unexpected("GWorld is encrypted (the decryption script has a GWorld hook); add Find[\"GWorld\"] to find it");

	const auto worldClass = engine.FindClass("World");
	if (!worldClass)
		return std::unexpected("there's no World class among the objects");

	std::unordered_set<uint64_t> worlds;

	engine.ForEachObject([&](const UObject& object)
	                     {
		                     if (object.IsA(*worldClass) && !object.NameString().starts_with("Default__"))
			                     worlds.insert(object.Address()); });

	if (worlds.empty())
		return std::unexpected("no World is loaded yet");

	std::unordered_set<uint64_t> holders;

	for (const auto& region : image.DataRegions())
	{
		if (!region.writable)
			continue;

		for (size_t offset = 0; offset + sizeof(uint64_t) <= region.bytes.size(); offset += sizeof(uint64_t))
		{
			uint64_t value = 0;
			std::memcpy(&value, region.bytes.data() + offset, sizeof(value));

			if (worlds.contains(value))
				holders.insert(region.start + offset);
		}
	}

	if (holders.size() == 1)
		return FoundOffset{ "GWorld", *holders.begin() - image.Base(), "the only global holding the World" };

	std::unordered_set<uint64_t> referenced;

	for (const auto target : image.AnchorTargets(worldAnchors))
	{
		const bool holdsWorld = holders.empty() ? image.IsData(target) && worlds.contains(image.ReadPointer(target)) : holders.contains(target);

		if (holdsWorld)
			referenced.insert(target);
	}

	if (referenced.size() == 1)
		return FoundOffset{ "GWorld", *referenced.begin() - image.Base(), "string references" };

	if (holders.empty())
		return std::unexpected("no global holds the World object");

	return std::unexpected(std::format("{} globals hold the World object and string references didn't single one out", holders.size()));
}

OffsetFinder::GlobalsSearch OffsetFinder::FindAll(const Process& process, const EngineConfig& config, const std::shared_ptr<Decryption>& decryption)
{
	auto search = FindGlobals(process, decryption.get(), true, true, 0, 0);

	auto engineConfig = config;

	for (const auto& found : search.found)
		engineConfig.SetOffsetRva(found.name, found.rva);

	auto engine = Engine::Create(process, engineConfig, decryption);

	if (!engine)
	{
		search.failures.push_back("GWorld: the engine couldn't be set up to look for it: " + engine.error());
		return search;
	}

	const auto& engineFound = (*engine)->FoundOffsets();
	const auto foundWorld = std::ranges::find(engineFound, "GWorld", &FoundOffset::name);

	if (foundWorld != engineFound.end())
	{
		search.found.push_back(*foundWorld);
		return search;
	}

	auto gWorld = FindGWorld(**engine);

	if (gWorld)
		search.found.push_back(std::move(*gWorld));
	else
		search.failures.push_back("GWorld: " + gWorld.error());

	return search;
}
