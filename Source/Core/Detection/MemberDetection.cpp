#include "Core/Detection/MemberDetection.hpp"

#include "Core/Detection/PointerValidation.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cctype>
#include <functional>
#include <iterator>
#include <span>
#include <optional>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace
{
	constexpr int pointerSize = 8;
	constexpr size_t headerSampleCount = 0x800;
	constexpr size_t nameSampleCount = 400;
	constexpr size_t pointerSampleCount = 200;
	constexpr size_t flagSampleCount = 0x200;
	constexpr size_t enumSampleCount = 64;
	constexpr size_t functionSampleCount = 2048;
	constexpr size_t ownerGroupCount = 24;
	constexpr size_t ownerGroupSampleCount = 64;
	constexpr size_t minimumOwnerGroupSize = 8;
	constexpr int maximumClassChain = 16;
	constexpr int maximumFieldChain = 512;
	constexpr int32_t maximumEnumCount = 1024;
	constexpr uint32_t maximumComparisonIndex = 0x3FFFFFFF;
	constexpr uint32_t maximumNameNumber = 0x100000;
	constexpr uint32_t maximumFlagValue = 0x0FFFFFFF;
	constexpr uint32_t commonObjectFlags = 0x43;
	constexpr int minimumCommonFlagCount = 0xA0;

	constexpr uint32_t functionFinal = 0x00000001;
	constexpr uint32_t functionRequiredApi = 0x00000002;
	constexpr uint32_t functionExec = 0x00000200;
	constexpr uint32_t functionNative = 0x00000400;
	constexpr uint32_t functionPublic = 0x00020000;
	constexpr uint32_t functionBlueprintCallable = 0x04000000;
	constexpr uint32_t functionBlueprintPure = 0x10000000;
	constexpr uint32_t functionConst = 0x40000000;

	constexpr uint32_t pureGetterFlags = functionFinal | functionNative | functionPublic | functionBlueprintCallable | functionBlueprintPure | functionConst;
	constexpr uint32_t execFlags = functionExec | functionNative | functionPublic;

	constexpr uint64_t castField = 0x1;
	constexpr uint64_t castEnum = 0x4;
	constexpr uint64_t castStruct = 0x8;
	constexpr uint64_t castScriptStruct = 0x10;
	constexpr uint64_t castClass = 0x20;
	constexpr uint64_t castActor = 0x1000000000;
	constexpr uint64_t maximumCastFlags = 0x0300000000000000;

	constexpr uint64_t guidPropertyFlags = 0x40000201;
	constexpr uint64_t colorPropertyFlags = 0x40000205;

	bool IsIdentifier(const std::string_view name)
	{
		if (name.size() < 3 || name.size() > 64)
			return false;

		const auto isFirst = [](const unsigned char character)
		{ return std::isalpha(character) || character == '_' || character == '/'; };

		const auto isRest = [](const unsigned char character)
		{ return std::isalnum(character) || character == '_' || character == '/'; };

		return isFirst(name.front()) && std::ranges::all_of(name.substr(1), isRest);
	}

	bool IsPrintableName(const std::string_view name)
	{
		return !name.empty() && name.size() <= 256 && std::ranges::all_of(name, [](const unsigned char character)
		                                                                  { return character > 0x20 && character < 0x7F; });
	}

	int Required(const size_t sampleCount)
	{
		return std::max(12, static_cast<int>(sampleCount * 3 / 4));
	}

	class Detector
	{
	public:
		Detector(const Process& process, const std::vector<uint64_t>& objects, NamePool& names, const bool fieldBased, const std::set<std::string>& skipped, MemberOffsets& offsets,
		         MemberDetection::Result& result) : process(process), objects(objects), names(names), fieldBased(fieldBased), skipped(skipped), offsets(offsets), result(result)
		{
			for (size_t index = 0; index < objects.size(); index++)
			{
				if (!PointerValidation::IsPlausiblePointer(objects[index]))
					continue;

				objectIndices.emplace(objects[index], static_cast<int32_t>(index));

				if (sample.size() < headerSampleCount)
					sample.push_back(objects[index]);
			}
		}

		void Run()
		{
			auto& object = offsets.object;

			const auto classPrivate = FindClassPrivate();
			if (!classPrivate)
			{
				result.objectsRecognized = false;
				return;
			}

			Measure("UObject.ClassPrivate", object.classPrivate, classPrivate);
			Measure("UObject.InternalIndex", object.internalIndex, FindInternalIndex());
			Measure("UObject.NamePrivate", object.namePrivate, FindNamePrivate());
			Measure("UObject.OuterPrivate", object.outerPrivate, FindOuterPrivate());

			MeasureNameOrder();
			MeasureDisplayIndex();

			Measure("UObject.ObjectFlags", object.objectFlags, FindObjectFlags());

			IndexObjects();

			result.usesFieldProperties = !HasPropertyObjects();

			auto& structure = offsets.structure;

			Measure("UStruct.SuperStruct", structure.superStruct, FindSuperStruct());
			Measure("UStruct.Children", structure.children, FindChildren());
			Measure("UField.Next", offsets.field.next, FindFieldNext());

			if (fieldBased)
			{
				Measure("UStruct.ChildProperties", structure.childProperties, FindChildProperties());
				MeasureFieldLayout();
			}

			Measure("UStruct.PropertiesSize", structure.propertiesSize, FindPropertiesSize());
			Measure("UStruct.MinAlignment", structure.minAlignment, FindMinAlignment());

			MeasureEnumNames();
			MeasureFunction();
			MeasureClass();
			MeasureProperty();
		}

	private:
		void Measure(const std::string& path, int& field, const std::optional<int> value)
		{
			if (skipped.contains(path))
				return;

			if (!value)
			{
				result.notFound.push_back(path);
				return;
			}

			field = *value;
			result.measured.emplace(path, field);
		}

		void Shift(const std::string& path, int& field, const int delta)
		{
			if (!skipped.contains(path) && field >= 0)
				field += delta;
		}

		[[nodiscard]] uint64_t ReadPointer(const uint64_t address) const { return process.Read<uint64_t>(address); }

		[[nodiscard]] uint32_t ReadUInt32(const uint64_t address) const { return process.Read<uint32_t>(address); }

		[[nodiscard]] bool IsObject(const uint64_t address) const { return objectIndices.contains(address); }

		[[nodiscard]] std::string NameAt(const uint64_t address) const
		{
			const auto comparisonIndex = ReadUInt32(address + std::max(offsets.name.comparisonIndex, 0));

			if (comparisonIndex == 0 || comparisonIndex > maximumComparisonIndex)
				return {};

			return names.Resolve(comparisonIndex);
		}

		[[nodiscard]] std::string ObjectName(const uint64_t objectAddress) const { return NameAt(objectAddress + offsets.object.namePrivate); }

		[[nodiscard]] uint64_t ClassOf(const uint64_t objectAddress) const { return ReadPointer(objectAddress + offsets.object.classPrivate); }

		[[nodiscard]] uint64_t OuterOf(const uint64_t objectAddress) const { return ReadPointer(objectAddress + offsets.object.outerPrivate); }

		[[nodiscard]] bool IsClassCycle(const uint64_t objectAddress, const int classOffset) const
		{
			uint64_t current = objectAddress;

			for (int depth = 0; depth < maximumClassChain; depth++)
			{
				const auto next = ReadPointer(current + classOffset);

				if (!IsObject(next))
					return false;

				if (next == current)
					return true;

				current = next;
			}

			return false;
		}

		[[nodiscard]] std::optional<int> FindClassPrivate() const
		{
			std::optional<std::pair<int, int>> best;

			for (int candidate = pointerSize; candidate < 0x50; candidate += pointerSize)
			{
				const auto cycles = static_cast<int>(std::ranges::count_if(sample, [&](const uint64_t objectAddress)
				                                                           { return IsClassCycle(objectAddress, candidate); }));

				if (cycles >= Required(sample.size()) && (!best || cycles > best->first))
					best = std::pair(cycles, candidate);
			}

			if (!best)
				return std::nullopt;

			return best->second;
		}

		[[nodiscard]] std::optional<int> FindInternalIndex() const
		{
			const int classOffset = offsets.object.classPrivate;

			for (int candidate = pointerSize; candidate < 0x40; candidate += 4)
			{
				if (candidate >= classOffset && candidate < classOffset + pointerSize)
					continue;

				const auto matches = std::ranges::count_if(sample, [&](const uint64_t objectAddress)
				                                           { return static_cast<int64_t>(ReadUInt32(objectAddress + candidate)) == objectIndices.at(objectAddress); });

				if (matches >= Required(sample.size()))
					return candidate;
			}

			return std::nullopt;
		}

		[[nodiscard]] bool HoldsObjectPointers(const int candidate) const
		{
			const size_t sampled = std::min(sample.size(), pointerSampleCount);

			const auto pointers = std::count_if(sample.begin(), sample.begin() + static_cast<std::ptrdiff_t>(sampled), [&](const uint64_t objectAddress)
			                                    { return IsObject(ReadPointer(objectAddress + candidate)); });

			return pointers * 2 > static_cast<int64_t>(sampled);
		}

		[[nodiscard]] std::optional<int> FindNamePrivate() const
		{
			const int classOffset = offsets.object.classPrivate;
			const int indexOffset = offsets.object.internalIndex;
			const int nameSize = offsets.name.record.size;
			const size_t sampled = std::min(sample.size(), nameSampleCount);

			std::optional<std::tuple<int, bool, int>> best;

			for (int candidate = pointerSize; candidate < 0x48; candidate += 4)
			{
				const bool overlapsClass = candidate < classOffset + pointerSize && classOffset < candidate + nameSize;
				const bool overlapsIndex = candidate <= indexOffset && indexOffset < candidate + nameSize;

				if (overlapsClass || overlapsIndex || HoldsObjectPointers(candidate))
					continue;

				const auto hits = static_cast<int>(std::count_if(sample.begin(), sample.begin() + static_cast<std::ptrdiff_t>(sampled), [&](const uint64_t objectAddress)
				                                                 { return IsIdentifier(NameAt(objectAddress + candidate)); }));

				const auto key = std::tuple(hits, candidate == classOffset + pointerSize, -candidate);

				if (hits * 2 >= static_cast<int>(sampled) && (!best || key > *best))
					best = key;
			}

			if (!best)
				return std::nullopt;

			return -std::get<2>(*best);
		}

		void MeasureNameOrder()
		{
			auto& object = offsets.object;
			auto& name = offsets.name;

			const bool standardOrder = name.comparisonIndex == 0 && name.number == 4 && name.displayIndex < 0;
			const bool canMove = !skipped.contains("UObject.NamePrivate") && !skipped.contains("FName.ComparisonIndex") && !skipped.contains("FName.Number");

			if (!standardOrder || !canMove || !result.measured.contains("UObject.NamePrivate"))
				return;

			const int numberBefore = object.namePrivate - 4;
			const int numberAfter = object.namePrivate + 4;

			const bool beforeOverlapsClass = numberBefore >= object.classPrivate && numberBefore < object.classPrivate + pointerSize;
			const bool beforeOverlapsOuter = numberBefore >= object.outerPrivate && numberBefore < object.outerPrivate + pointerSize;

			if (numberBefore < pointerSize || beforeOverlapsClass || beforeOverlapsOuter || numberBefore == object.internalIndex)
				return;

			const size_t sampled = std::min(sample.size(), nameSampleCount);
			const auto isNumber = [](const uint32_t value)
			{ return value <= maximumNameNumber; };

			int numbersBefore = 0;
			int numbersAfter = 0;

			for (size_t index = 0; index < sampled; index++)
			{
				if (isNumber(ReadUInt32(sample[index] + numberBefore)))
					numbersBefore++;

				if (isNumber(ReadUInt32(sample[index] + numberAfter)))
					numbersAfter++;
			}

			const int sampledCount = static_cast<int>(sampled);
			const int invalidAfter = sampledCount - numbersAfter;
			const bool numberComesFirst = numbersBefore == sampledCount && invalidAfter >= std::max(4, sampledCount / 50);

			if (!numberComesFirst)
				return;

			object.namePrivate = numberBefore;
			result.measured["UObject.NamePrivate"] = numberBefore;

			Measure("FName.ComparisonIndex", name.comparisonIndex, 4);
			Measure("FName.Number", name.number, 0);
		}

		void MeasureDisplayIndex()
		{
			auto& name = offsets.name;
			const int nameOffset = offsets.object.namePrivate;

			const bool hasBothFields = name.displayIndex >= 0 && name.number >= 0;
			const bool canSwap = !skipped.contains("FName.Number") && !skipped.contains("FName.DisplayIndex");

			if (!hasBothFields || !canSwap || !result.measured.contains("UObject.NamePrivate"))
				return;

			const size_t sampled = std::min(sample.size(), nameSampleCount);

			int displayMatches = 0;
			int numberMatches = 0;

			for (size_t index = 0; index < sampled; index++)
			{
				const uint64_t nameAddress = sample[index] + nameOffset;
				const auto comparisonIndex = ReadUInt32(nameAddress + name.comparisonIndex);

				if (!comparisonIndex)
					continue;

				if (ReadUInt32(nameAddress + name.displayIndex) == comparisonIndex)
					displayMatches++;

				if (ReadUInt32(nameAddress + name.number) == comparisonIndex)
					numberMatches++;
			}

			if (numberMatches <= displayMatches || numberMatches < Required(sampled))
				return;

			const int displayOffset = name.number;
			const int numberOffset = name.displayIndex;

			Measure("FName.DisplayIndex", name.displayIndex, displayOffset);
			Measure("FName.Number", name.number, numberOffset);
		}

		[[nodiscard]] std::optional<int> FindOuterPrivate() const
		{
			const int classOffset = offsets.object.classPrivate;
			const int nameOffset = offsets.object.namePrivate;
			const int nameSize = offsets.name.record.size;

			std::optional<std::pair<int, int>> best;

			for (int candidate = pointerSize; candidate < 0x50; candidate += pointerSize)
			{
				const bool overlapsName = candidate < nameOffset + nameSize && nameOffset < candidate + pointerSize;

				if (candidate == classOffset || overlapsName)
					continue;

				const auto hits = static_cast<int>(std::ranges::count_if(sample, [&](const uint64_t objectAddress)
				                                                         { return IsObject(ReadPointer(objectAddress + candidate)); }));

				if (hits * 2 >= static_cast<int>(sample.size()) && (!best || hits > best->first))
					best = std::pair(hits, candidate);
			}

			if (!best)
				return std::nullopt;

			return best->second;
		}

		[[nodiscard]] bool IsHeaderField(const int candidate) const
		{
			const auto& object = offsets.object;
			const int nameSize = offsets.name.record.size;

			const bool inClass = candidate >= object.classPrivate && candidate < object.classPrivate + pointerSize;
			const bool inOuter = candidate >= object.outerPrivate && candidate < object.outerPrivate + pointerSize;
			const bool inName = candidate >= object.namePrivate && candidate < object.namePrivate + nameSize;

			return inClass || inOuter || inName || candidate == object.internalIndex;
		}

		[[nodiscard]] std::optional<int> FindObjectFlags() const
		{
			const size_t sampled = std::min(sample.size(), flagSampleCount);
			const std::span flagSample(sample.data(), sampled);

			for (int candidate = pointerSize; candidate < 0x40; candidate += 4)
			{
				if (IsHeaderField(candidate))
					continue;

				const auto commonCount = std::ranges::count_if(flagSample, [&](const uint64_t objectAddress)
				                                               { return ReadUInt32(objectAddress + candidate) == commonObjectFlags; });

				if (commonCount > minimumCommonFlagCount)
					return candidate;
			}

			for (int candidate = pointerSize; candidate < 0x40; candidate += 4)
			{
				if (IsHeaderField(candidate))
					continue;

				std::unordered_map<uint32_t, int> counts;
				int smallValues = 0;

				for (const auto objectAddress : flagSample)
				{
					const auto value = ReadUInt32(objectAddress + candidate);

					if (value > maximumFlagValue)
						continue;

					smallValues++;
					counts[value]++;
				}

				if (smallValues < static_cast<int>(sampled * 3 / 4) || counts.size() < 2)
					continue;

				const auto modal = std::ranges::max_element(counts, {}, &std::pair<const uint32_t, int>::second);

				if (modal->second * 2 >= smallValues && std::popcount(modal->first) <= 16)
					return candidate;
			}

			return std::nullopt;
		}

		void IndexObjects()
		{
			for (const auto objectAddress : objects)
			{
				if (!PointerValidation::IsPlausiblePointer(objectAddress))
					continue;

				const auto outer = OuterOf(objectAddress);

				if (outer)
					ownedObjects[outer].push_back(objectAddress);

				objectsByName[ObjectName(objectAddress)].push_back(objectAddress);
			}
		}

		[[nodiscard]] bool HasPropertyObjects() const
		{
			const auto intPropertyClass = FindTyped("IntProperty", "Class");
			if (!intPropertyClass)
				return false;

			return std::ranges::any_of(objects, [&](const uint64_t objectAddress)
			                           {
				                           const bool isPropertyInstance = PointerValidation::IsPlausiblePointer(objectAddress) && ClassOf(objectAddress) == intPropertyClass;

				                           return isPropertyInstance && !ObjectName(objectAddress).starts_with("Default__"); });
		}

		[[nodiscard]] std::string ClassNameOf(const uint64_t objectAddress) const
		{
			const auto classAddress = ClassOf(objectAddress);

			return IsObject(classAddress) ? ObjectName(classAddress) : std::string();
		}

		[[nodiscard]] uint64_t FindTyped(const std::string& name, const std::string_view className) const
		{
			const auto found = objectsByName.find(name);
			if (found == objectsByName.end())
				return 0;

			for (const auto objectAddress : found->second)
			{
				if (ClassNameOf(objectAddress) == className)
					return objectAddress;
			}

			return 0;
		}

		[[nodiscard]] uint64_t FindClass(const std::string& name) const { return FindTyped(name, "Class"); }

		[[nodiscard]] uint64_t FindStruct(const std::string& name) const { return FindTyped(name, "ScriptStruct"); }

		[[nodiscard]] uint64_t FindEnum(const std::string& name) const { return FindTyped(name, "Enum"); }

		[[nodiscard]] uint64_t FindFunction(const std::initializer_list<std::string> functionNames) const
		{
			for (const auto& name : functionNames)
			{
				const auto function = FindTyped(name, "Function");

				if (function)
					return function;
			}

			return 0;
		}

		[[nodiscard]] std::optional<int> FindPointerPair(const std::array<std::pair<uint64_t, uint64_t>, 2>& pairs, const int start, const int end) const
		{
			for (const auto& [owner, expected] : pairs)
			{
				if (!owner || !expected)
					return std::nullopt;
			}

			for (int candidate = start; candidate < end; candidate += pointerSize)
			{
				const bool allMatch = std::ranges::all_of(pairs, [&](const auto& pair)
				                                          { return ReadPointer(pair.first + candidate) == pair.second; });

				if (allMatch)
					return candidate;
			}

			return std::nullopt;
		}

		[[nodiscard]] std::optional<int> FindSuperStruct() const
		{
			const auto structClass = FindClass("Struct");
			const auto fieldClass = FindClass("Field");
			const auto classClass = FindClass("Class");

			const auto found = FindPointerPair({ { { structClass, fieldClass }, { classClass, structClass } } }, 0x20, 0x100);
			if (found)
				return found;

			const auto character = FindClass("Character");
			const auto pawn = FindClass("Pawn");
			const auto actor = FindClass("Actor");

			return FindPointerPair({ { { character, pawn }, { pawn, actor } } }, 0x20, 0x400);
		}

		[[nodiscard]] int HeaderEnd() const
		{
			const auto& object = offsets.object;

			const int end = std::max({ object.classPrivate + pointerSize, object.outerPrivate + pointerSize, object.namePrivate + offsets.name.record.size, offsets.structure.superStruct + pointerSize });

			return (end + pointerSize - 1) & ~(pointerSize - 1);
		}

		[[nodiscard]] std::optional<int> FindChildren() const
		{
			std::map<int, int> votes;

			for (const auto& [owner, owned] : ownedObjects)
			{
				if (owned.size() < 2 || ClassNameOf(owner) != "Class")
					continue;

				const std::unordered_set<uint64_t> ownedSet(owned.begin(), owned.end());

				for (int candidate = HeaderEnd(); candidate < 0x100; candidate += pointerSize)
				{
					if (ownedSet.contains(ReadPointer(owner + candidate)))
						votes[candidate]++;
				}
			}

			if (votes.empty())
				return std::nullopt;

			const auto best = std::ranges::max_element(votes, [](const auto& left, const auto& right)
			                                           { return std::pair(left.second, -left.first) < std::pair(right.second, -right.first); });

			if (best->second < 8)
				return std::nullopt;

			return best->first;
		}

		[[nodiscard]] bool IsChainedField(const uint64_t objectAddress) const
		{
			const auto className = ClassNameOf(objectAddress);

			return className.ends_with("Function") || (!fieldBased && className.ends_with("Property"));
		}

		[[nodiscard]] std::optional<int> FindFieldNext() const
		{
			std::vector<std::vector<uint64_t>> groups;

			for (const auto& [owner, owned] : ownedObjects)
			{
				std::vector<uint64_t> fields;

				std::ranges::copy_if(owned, std::back_inserter(fields), [this](const uint64_t objectAddress)
				                     { return IsChainedField(objectAddress); });

				if (fields.size() >= minimumOwnerGroupSize)
					groups.push_back(std::move(fields));
			}

			std::ranges::sort(groups, std::greater{}, &std::vector<uint64_t>::size);

			if (groups.size() > ownerGroupCount)
				groups.resize(ownerGroupCount);

			std::map<int, int> hits;

			for (const auto& group : groups)
			{
				const std::unordered_set<uint64_t> siblings(group.begin(), group.end());
				const size_t sampled = std::min(group.size(), ownerGroupSampleCount);

				for (size_t index = 0; index < sampled; index++)
				{
					for (int candidate = 0x20; candidate <= 0x100; candidate += pointerSize)
					{
						const auto next = ReadPointer(group[index] + candidate);

						if (next != group[index] && siblings.contains(next))
							hits[candidate]++;
					}
				}
			}

			if (hits.empty())
				return std::nullopt;

			const auto best = std::ranges::max_element(hits, {}, &std::pair<const int, int>::second);

			if (best->second < static_cast<int>(groups.size()))
				return std::nullopt;

			return best->first;
		}

		[[nodiscard]] std::optional<int> FindChildProperties() const
		{
			const std::array anchors{ FindStruct("Color"), FindStruct("Guid"), FindStruct("Vector") };

			if (std::ranges::contains(anchors, 0ull))
				return std::nullopt;

			const int start = std::max(offsets.structure.children + pointerSize, HeaderEnd());

			for (int candidate = start; candidate < 0x80; candidate += pointerSize)
			{
				const bool allFields = std::ranges::all_of(anchors, [&](const uint64_t anchor)
				                                           {
					                                           const auto field = ReadPointer(anchor + candidate);
					                                           return PointerValidation::IsPlausiblePointer(field) && !IsObject(field) && process.IsInsideMainModule(ReadPointer(field)); });

				if (allFields)
					return candidate;
			}

			return std::nullopt;
		}

		[[nodiscard]] std::string FieldClassName(const uint64_t field, const int classOffset, const int nameOffset) const
		{
			const auto fieldClass = ReadPointer(field + classOffset);

			if (!PointerValidation::IsPlausiblePointer(fieldClass) || IsObject(fieldClass))
				return {};

			return NameAt(fieldClass + nameOffset);
		}

		void MeasureFieldLayout()
		{
			const auto guidField = ReadPointer(FindStruct("Guid") + offsets.structure.childProperties);
			const auto vectorField = ReadPointer(FindStruct("Vector") + offsets.structure.childProperties);

			const bool hasFields = PointerValidation::IsPlausiblePointer(guidField) && PointerValidation::IsPlausiblePointer(vectorField);

			std::optional<std::pair<int, int>> classLayout;

			for (int classOffset = pointerSize; hasFields && !classLayout && classOffset < 0x30; classOffset += pointerSize)
			{
				for (int nameOffset = 0; nameOffset <= 0x18; nameOffset += 4)
				{
					const bool namesProperty = FieldClassName(guidField, classOffset, nameOffset).ends_with("Property") && FieldClassName(vectorField, classOffset, nameOffset).ends_with("Property");

					if (namesProperty)
					{
						classLayout = std::pair(classOffset, nameOffset);
						break;
					}
				}
			}

			Measure("FField.ClassPrivate", offsets.ffield.classPrivate, classLayout ? std::optional(classLayout->first) : std::nullopt);
			Measure("FFieldClass.Name", offsets.fieldClass.name, classLayout ? std::optional(classLayout->second) : std::nullopt);

			std::optional<int> nameOffset;

			for (int candidate = pointerSize; hasFields && candidate < 0x48; candidate += 4)
			{
				if (NameAt(guidField + candidate) == "A" && NameAt(vectorField + candidate) == "X")
				{
					nameOffset = candidate;
					break;
				}
			}

			std::optional<int> nextOffset;

			for (int candidate = pointerSize; nameOffset && candidate < 0x48; candidate += pointerSize)
			{
				const auto guidNext = ReadPointer(guidField + candidate);
				const auto vectorNext = ReadPointer(vectorField + candidate);

				if (NameAt(guidNext + *nameOffset) == "B" && NameAt(vectorNext + *nameOffset) == "Y")
				{
					nextOffset = candidate;
					break;
				}
			}

			const int previousName = offsets.ffield.namePrivate;

			Measure("FField.NamePrivate", offsets.ffield.namePrivate, nameOffset);
			Measure("FField.Next", offsets.ffield.next, nextOffset);

			Shift("FField.FlagsPrivate", offsets.ffield.flagsPrivate, offsets.ffield.namePrivate - previousName);
		}

		[[nodiscard]] uint64_t FirstChild(const uint64_t owner) const
		{
			return ReadPointer(owner + (fieldBased ? offsets.structure.childProperties : offsets.structure.children));
		}

		[[nodiscard]] uint64_t NextChild(const uint64_t field) const { return ReadPointer(field + (fieldBased ? offsets.ffield.next : offsets.field.next)); }

		[[nodiscard]] std::string ChildName(const uint64_t field) const { return NameAt(field + (fieldBased ? offsets.ffield.namePrivate : offsets.object.namePrivate)); }

		[[nodiscard]] uint64_t FindChild(const uint64_t owner, const std::string_view childName) const
		{
			if (!owner)
				return 0;

			uint64_t field = FirstChild(owner);

			for (int depth = 0; depth < maximumFieldChain && PointerValidation::IsPlausiblePointer(field); depth++)
			{
				if (ChildName(field) == childName)
					return field;

				field = NextChild(field);
			}

			return 0;
		}

		[[nodiscard]] std::optional<int> FindUInt32(const std::vector<std::pair<uint64_t, uint32_t>>& expectations, const int start, const int end, const int step) const
		{
			for (const auto& [owner, expected] : expectations)
			{
				if (!owner)
					return std::nullopt;
			}

			for (int candidate = start; candidate < end; candidate += step)
			{
				const bool allMatch = std::ranges::all_of(expectations, [&](const auto& expectation)
				                                          { return ReadUInt32(expectation.first + candidate) == expectation.second; });

				if (allMatch)
					return candidate;
			}

			return std::nullopt;
		}

		[[nodiscard]] std::optional<int> FindPropertiesSize() const
		{
			const auto color = FindStruct("Color");
			const auto guid = FindStruct("Guid");

			return FindUInt32({ { color, 4 }, { guid, 0x10 } }, 0x20, 0x120, 4);
		}

		[[nodiscard]] std::optional<int> FindMinAlignment() const
		{
			const auto transform = FindStruct("Transform");
			const auto playerController = FindClass("PlayerController");

			return FindUInt32({ { transform, 0x10 }, { playerController, 8 } }, offsets.structure.propertiesSize + 4, 0x120, 4);
		}

		void MeasureEnumNames()
		{
			auto& enumeration = offsets.enumeration;

			std::vector<uint64_t> enums;

			for (const auto objectAddress : objects)
			{
				if (enums.size() >= enumSampleCount)
					break;

				if (PointerValidation::IsPlausiblePointer(objectAddress) && ClassNameOf(objectAddress) == "Enum")
					enums.push_back(objectAddress);
			}

			std::optional<int> namesOffset;

			for (int candidate = offsets.field.next + pointerSize; enums.size() >= 3 && candidate < 0x80; candidate += pointerSize)
			{
				const auto namedEnums = std::ranges::count_if(enums, [&](const uint64_t enumAddress)
				                                              {
					                                              const auto entries = ReadPointer(enumAddress + candidate);
					                                              const auto count = process.Read<int32_t>(enumAddress + candidate + enumeration.namesCountOffset);

					                                              return PointerValidation::IsPlausiblePointer(entries) && count > 0 && count <= maximumEnumCount && IsPrintableName(NameAt(entries)); });

				if (namedEnums >= static_cast<int64_t>(enums.size() * 3 / 4))
				{
					namesOffset = candidate;
					break;
				}
			}

			const int previousNames = enumeration.names;

			Measure("UEnum.Names", enumeration.names, namesOffset);

			Shift("UEnum.CppForm", enumeration.cppForm, enumeration.names - previousNames);
		}

		void MeasureFunction()
		{
			auto& function = offsets.function;

			const auto getter = FindFunction({ "WasInputKeyJustReleased", "WasInputKeyJustPressed" });
			const auto command = FindFunction({ "ToggleSpeaking", "SwitchLevel", "K2_TeleportTo", "AddActorWorldOffset" });

			std::optional<int> flagsOffset;

			for (int candidate = 0x30; getter && candidate < 0x140; candidate += 4)
			{
				const auto getterFlags = ReadUInt32(getter + candidate) & ~functionRequiredApi;
				const bool commandMatches = !command || (ReadUInt32(command + candidate) & execFlags) == execFlags;

				if (getterFlags == pureGetterFlags && commandMatches)
				{
					flagsOffset = candidate;
					break;
				}
			}

			const int previousFlags = function.functionFlags;

			Measure("UFunction.FunctionFlags", function.functionFlags, flagsOffset);

			const int delta = function.functionFlags - previousFlags;

			for (const auto& [path, field] : std::initializer_list<std::pair<const char*, int*>>{
			         { "UFunction.RepOffset", &function.repOffset },
			         { "UFunction.NumParms", &function.numParms },
			         { "UFunction.ParmsSize", &function.parmsSize },
			         { "UFunction.ReturnValueOffset", &function.returnValueOffset },
			         { "UFunction.RPCId", &function.rpcId },
			         { "UFunction.RPCResponseId", &function.rpcResponseId },
			         { "UFunction.FirstPropertyToInit", &function.firstPropertyToInit },
			         { "UFunction.EventGraphFunction", &function.eventGraphFunction },
			         { "UFunction.EventGraphCallOffset", &function.eventGraphCallOffset },
			         { "UFunction.SingletonPtr", &function.singletonPtr },
			         { "UFunction.Func", &function.func },
			     })
				Shift(path, *field, delta);

			std::vector<uint64_t> functions;

			for (const auto objectAddress : objects)
			{
				if (functions.size() >= functionSampleCount)
					break;

				if (PointerValidation::IsPlausiblePointer(objectAddress) && ClassNameOf(objectAddress) == "Function")
					functions.push_back(objectAddress);
			}

			std::optional<std::pair<int64_t, int>> best;

			for (int candidate = function.functionFlags + 4; functions.size() >= 8 && candidate < 0x200; candidate++)
			{
				if (candidate % pointerSize)
					continue;

				const auto codePointers = std::ranges::count_if(functions, [&](const uint64_t functionAddress)
				                                                { return process.IsInsideMainModule(ReadPointer(functionAddress + candidate)); });

				if (codePointers >= Required(functions.size()) && (!best || codePointers > best->first))
					best = std::pair(codePointers, candidate);
			}

			Measure("UFunction.Func", function.func, best ? std::optional(best->second) : std::nullopt);
		}

		[[nodiscard]] static bool IsCastFlags(const uint64_t value) { return value < maximumCastFlags; }

		[[nodiscard]] std::optional<int> FindCastFlags() const
		{
			const auto classClass = FindClass("Class");
			const auto actorClass = FindClass("Actor");
			const auto scriptStructClass = FindClass("ScriptStruct");
			const auto enumClass = FindClass("Enum");

			if (!classClass)
				return std::nullopt;

			constexpr uint64_t classObjectFlags = castField | castStruct | castClass;
			constexpr uint64_t scriptStructFlags = castField | castStruct | castScriptStruct;
			constexpr uint64_t enumFlags = castField | castEnum;

			const int start = offsets.structure.superStruct + pointerSize;

			for (int candidate = start; actorClass && candidate < 0x200; candidate += pointerSize)
			{
				const auto classFlags = ReadPointer(classClass + candidate);
				const auto actorFlags = ReadPointer(actorClass + candidate);

				if (IsCastFlags(classFlags) && IsCastFlags(actorFlags) && (classFlags & classObjectFlags) == classObjectFlags && (actorFlags & castActor))
					return candidate;
			}

			for (int candidate = start; scriptStructClass && enumClass && candidate < 0x200; candidate += pointerSize)
			{
				const auto classFlags = ReadPointer(classClass + candidate);
				const auto structFlags = ReadPointer(scriptStructClass + candidate);
				const auto enumObjectFlags = ReadPointer(enumClass + candidate);

				const bool classMatches = IsCastFlags(classFlags) && (classFlags & classObjectFlags) == classObjectFlags;
				const bool structMatches = IsCastFlags(structFlags) && (structFlags & scriptStructFlags) == scriptStructFlags && !(structFlags & castClass);
				const bool enumMatches = IsCastFlags(enumObjectFlags) && (enumObjectFlags & enumFlags) == enumFlags && !(enumObjectFlags & castStruct);

				if (classMatches && structMatches && enumMatches)
					return candidate;
			}

			return std::nullopt;
		}

		[[nodiscard]] uint64_t FindObject(const std::string& name) const
		{
			const auto found = objectsByName.find(name);

			return found != objectsByName.end() ? found->second.front() : 0;
		}

		void MeasureClass()
		{
			auto& classOffsets = offsets.classOffsets;

			const int previousCastFlags = classOffsets.classCastFlags;

			Measure("UClass.ClassCastFlags", classOffsets.classCastFlags, FindCastFlags());

			const int delta = classOffsets.classCastFlags - previousCastFlags;

			Shift("UClass.ClassFlags", classOffsets.classFlags, delta);
			Shift("UClass.ClassWithin", classOffsets.classWithin, delta);

			const auto defaultObject = FindPointerPair(
			    { { { FindClass("Actor"), FindObject("Default__Actor") }, { FindClass("Object"), FindObject("Default__Object") } } }, classOffsets.classCastFlags + pointerSize, 0x200);

			Measure("UClass.ClassDefaultObject", classOffsets.classDefaultObject, defaultObject);
		}

		[[nodiscard]] PropertyFamilyOffsets& Family() { return fieldBased ? offsets.fProperties : offsets.uProperties; }

		[[nodiscard]] std::string FamilyPath(const std::string_view className, const std::string_view member) const
		{
			return std::string(fieldBased ? "F" : "U") + std::string(className) + "." + std::string(member);
		}

		void MeasureProperty()
		{
			auto& property = Family().property;

			const auto guid = FindStruct("Guid");
			const auto color = FindStruct("Color");

			const auto guidA = FindChild(guid, "A");
			const auto guidC = FindChild(guid, "C");
			const auto guidD = FindChild(guid, "D");

			const auto colorB = FindChild(color, "B");
			const auto colorG = FindChild(color, "G");
			const auto colorR = FindChild(color, "R");

			const int fieldEnd = fieldBased ? offsets.ffield.namePrivate : offsets.field.next;

			struct SizeFields
			{
				int arrayDim = 0;
				int elementSize = 0;
			};

			const auto findSizeFields = [&](const int width) -> std::optional<SizeFields>
			{
				const auto readSize = [&](const uint64_t field, const int offset) -> uint32_t
				{ return width == 2 ? process.Read<uint16_t>(field + offset) : ReadUInt32(field + offset); };

				for (int candidate = fieldEnd; guidA && guidC && guidD && candidate < 0x80; candidate += width)
				{
					const bool allFour = readSize(guidA, candidate) == 4 && readSize(guidC, candidate) == 4 && readSize(guidD, candidate) == 4;

					if (!allFour)
						continue;

					for (int arrayDim = candidate - width; arrayDim >= candidate - 8 && arrayDim >= fieldEnd; arrayDim -= width)
					{
						if (readSize(guidA, arrayDim) == 1 && readSize(guidD, arrayDim) == 1)
							return SizeFields{ arrayDim, candidate };
					}
				}

				return std::nullopt;
			};

			int sizeBytes = property.sizeFieldBytes;
			auto sizeFields = findSizeFields(sizeBytes);

			if (!sizeFields && !skipped.contains(FamilyPath("Property", "ElementSize")))
			{
				const int otherWidth = sizeBytes == 2 ? 4 : 2;

				sizeFields = findSizeFields(otherWidth);

				if (sizeFields)
				{
					sizeBytes = otherWidth;
					property.sizeFieldBytes = otherWidth;
				}
			}

			if (sizeFields)
				result.shortPropertySizes = sizeBytes == 2;

			Measure(FamilyPath("Property", "ElementSize"), property.elementSize, sizeFields ? std::optional(sizeFields->elementSize) : std::nullopt);
			Measure(FamilyPath("Property", "ArrayDim"), property.arrayDim, sizeFields ? std::optional(sizeFields->arrayDim) : std::nullopt);

			const int previousOffset = property.offset;

			Measure(FamilyPath("Property", "Offset_Internal"), property.offset, FindUInt32({ { colorB, 0 }, { colorG, 1 }, { guidC, 8 } }, fieldEnd, 0x80, 4));

			std::optional<int> flagsOffset;

			for (int candidate = fieldEnd & ~(pointerSize - 1); guidA && colorR && candidate < 0x80; candidate += pointerSize)
			{
				const bool overlapsKnown = (property.offset >= candidate && property.offset < candidate + pointerSize) || (property.elementSize >= candidate && property.elementSize < candidate + pointerSize);

				if (overlapsKnown)
					continue;

				const auto guidFlags = process.Read<uint64_t>(guidA + candidate);
				const auto colorFlags = process.Read<uint64_t>(colorR + candidate);

				if ((guidFlags & guidPropertyFlags) == guidPropertyFlags && (colorFlags & colorPropertyFlags) == colorPropertyFlags)
				{
					flagsOffset = candidate;
					break;
				}
			}

			Measure(FamilyPath("Property", "PropertyFlags"), property.propertyFlags, flagsOffset);

			const int linkDelta = property.offset - previousOffset;

			Shift(FamilyPath("Property", "RepNotifyFunc"), property.repNotifyFunc, linkDelta);
			Shift(FamilyPath("Property", "PropertyLinkNext"), property.propertyLinkNext, linkDelta);
			Shift(FamilyPath("Property", "NextRef"), property.nextRef, linkDelta);
			Shift(FamilyPath("Property", "DestructorLinkNext"), property.destructorLinkNext, linkDelta);
			Shift(FamilyPath("Property", "PostConstructLinkNext"), property.postConstructLinkNext, linkDelta);

			MeasurePropertySubclasses();
		}

		void MeasurePropertySubclasses()
		{
			auto& family = Family();

			const int searchStart = family.property.offset & ~(pointerSize - 1);

			const auto controller = FindClass("Controller");
			const auto objectClass = FindPointerPair({ { { FindChild(controller, "PlayerState"), FindClass("PlayerState") }, { FindChild(controller, "Pawn"), FindClass("Pawn") } } }, searchStart, 0xA0);

			const int delta = objectClass ? *objectClass - family.objectProperty.propertyClass : 0;

			const std::initializer_list<std::tuple<const char*, const char*, int*>> subclassMembers{
				{ "ByteProperty", "Enum", &family.byteProperty.enumObject },
				{ "BoolProperty", "FieldSize", &family.boolProperty.fieldSize },
				{ "BoolProperty", "ByteOffset", &family.boolProperty.byteOffset },
				{ "BoolProperty", "ByteMask", &family.boolProperty.byteMask },
				{ "BoolProperty", "FieldMask", &family.boolProperty.fieldMask },
				{ "ClassProperty", "MetaClass", &family.classProperty.metaClass },
				{ "SoftClassProperty", "MetaClass", &family.softClassProperty.metaClass },
				{ "InterfaceProperty", "InterfaceClass", &family.interfaceProperty.interfaceClass },
				{ "StructProperty", "Struct", &family.structProperty.structObject },
				{ "ArrayProperty", "Inner", &family.arrayProperty.inner },
				{ "ArrayProperty", "ArrayFlags", &family.arrayProperty.arrayFlags },
				{ "MapProperty", "KeyProp", &family.mapProperty.keyProperty },
				{ "MapProperty", "ValueProp", &family.mapProperty.valueProperty },
				{ "SetProperty", "ElementProp", &family.setProperty.elementProperty },
				{ "DelegateProperty", "SignatureFunction", &family.delegateProperty.signatureFunction },
				{ "MulticastDelegateProperty", "SignatureFunction", &family.multicastDelegateProperty.signatureFunction },
				{ "EnumProperty", "UnderlyingProp", &family.enumProperty.underlyingProperty },
				{ "EnumProperty", "Enum", &family.enumProperty.enumObject },
				{ "FieldPathProperty", "PropertyClass", &family.fieldPathProperty.propertyClass },
			};

			for (const auto& [className, member, field] : subclassMembers)
				Shift(FamilyPath(className, member), *field, delta);

			Measure(FamilyPath("ObjectPropertyBase", "PropertyClass"), family.objectProperty.propertyClass, objectClass);

			const auto twoVectors = FindStruct("TwoVectors");
			const auto vector = FindStruct("Vector");

			Measure(FamilyPath("StructProperty", "Struct"), family.structProperty.structObject,
			        FindPointerPair({ { { FindChild(twoVectors, "v1"), vector }, { FindChild(twoVectors, "v2"), vector } } }, searchStart, 0xA0));

			const auto responses = FindStruct("CollisionResponseContainer");
			const auto response = FindEnum("ECollisionResponse");

			Measure(FamilyPath("ByteProperty", "Enum"), family.byteProperty.enumObject,
			        FindPointerPair({ { { FindChild(responses, "GameTraceChannel1"), response }, { FindChild(responses, "GameTraceChannel2"), response } } }, searchStart, 0xA0));

			const auto enumObject = FindPointerPair(
			    { { { FindChild(FindClass("ActorComponent"), "CreationMethod"), FindEnum("EComponentCreationMethod") }, { FindChild(FindClass("Pawn"), "AutoPossessAI"), FindEnum("EAutoPossessAI") } } },
			    searchStart + pointerSize, 0xA0);

			Measure(FamilyPath("EnumProperty", "Enum"), family.enumProperty.enumObject, enumObject);
			Measure(FamilyPath("EnumProperty", "UnderlyingProp"), family.enumProperty.underlyingProperty, enumObject ? std::optional(*enumObject - pointerSize) : std::nullopt);

			MeasureBoolProperty(family);

			const auto debugProperties = FindChild(FindClass("GameViewportClient"), "DebugProperties");
			const int propertyEnd = family.objectProperty.propertyClass;

			std::optional<int> innerOffset;

			for (int candidate = propertyEnd; debugProperties && candidate < propertyEnd + 0x20; candidate += pointerSize)
			{
				if (PointerValidation::IsPlausiblePointer(ReadPointer(debugProperties + candidate)))
				{
					innerOffset = candidate;
					break;
				}
			}

			Measure(FamilyPath("ArrayProperty", "Inner"), family.arrayProperty.inner, innerOffset);
		}

		void MeasureBoolProperty(PropertyFamilyOffsets& family)
		{
			const auto nativeBool = FindChild(FindClass("Engine"), "bIsOverridingSelectedColor");

			std::optional<int> boolBase;

			for (int candidate = family.property.offset + 4; nativeBool && candidate < family.property.offset + 0x40; candidate++)
			{
				std::array<uint8_t, 4> bytes{};
				process.Read(nativeBool + candidate, bytes.data(), bytes.size());

				const auto [fieldSize, byteOffset, byteMask, fieldMask] = bytes;

				if (fieldSize == 1 && byteOffset == 0 && std::has_single_bit(byteMask) && fieldMask == 0xFF)
				{
					boolBase = candidate;
					break;
				}
			}

			auto& boolProperty = family.boolProperty;

			Measure(FamilyPath("BoolProperty", "FieldSize"), boolProperty.fieldSize, boolBase);
			Measure(FamilyPath("BoolProperty", "ByteOffset"), boolProperty.byteOffset, boolBase ? std::optional(*boolBase + 1) : std::nullopt);
			Measure(FamilyPath("BoolProperty", "ByteMask"), boolProperty.byteMask, boolBase ? std::optional(*boolBase + 2) : std::nullopt);
			Measure(FamilyPath("BoolProperty", "FieldMask"), boolProperty.fieldMask, boolBase ? std::optional(*boolBase + 3) : std::nullopt);
		}

		const Process& process;
		const std::vector<uint64_t>& objects;
		NamePool& names;
		bool fieldBased = false;
		const std::set<std::string>& skipped;
		MemberOffsets& offsets;
		MemberDetection::Result& result;
		std::vector<uint64_t> sample;
		std::unordered_map<uint64_t, int32_t> objectIndices;
		std::unordered_map<uint64_t, std::vector<uint64_t>> ownedObjects;
		std::unordered_map<std::string, std::vector<uint64_t>> objectsByName;
	};

	std::map<std::string, int> MemberValues(MemberOffsets offsets)
	{
		std::map<std::string, int> values;

		offsets.ForEach([&values](const std::string_view className, const std::string_view memberName, const int& offset)
		                { values[std::string(className) + "." + std::string(memberName)] = offset; });

		return values;
	}
}

MemberDetection::Result MemberDetection::Run(const Process& process, const std::vector<uint64_t>& objects, NamePool& names, const bool fieldBased, const std::set<std::string>& skipped, MemberOffsets& offsets)
{
	Result result;

	const auto tableValues = MemberValues(offsets);

	Detector(process, objects, names, fieldBased, skipped, offsets, result).Run();

	for (const auto& [path, value] : MemberValues(offsets))
	{
		const auto table = tableValues.find(path);

		if (table != tableValues.end() && table->second != value)
			result.changed.emplace(path, value);
	}

	return result;
}
