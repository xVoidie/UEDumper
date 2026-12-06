#include "Apps/Desktop/Windows/LiveWindow.hpp"

#include "Core/Base/Logger.hpp"
#include "Apps/Desktop/SampleData.hpp"
#include "Apps/Desktop/State.hpp"
#include "Apps/Desktop/Windows/EditorWindow.hpp"

#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/StringUtilities.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <format>
#include <set>
#include <unordered_map>

namespace
{
	using SampleData::TypeToken;
	using Clock = std::chrono::steady_clock;

	struct Inspector
	{
		std::string id;
		std::string name;
		std::string className;
		uint64_t address = 0;
		std::string origin;
	};

	struct InspectorView
	{
		Rml::String name;
		Rml::String sub;
		bool selected = false;
	};

	struct OptionView
	{
		Rml::String name;
		Rml::String value;
	};

	struct VectorField
	{
		Rml::String label;
		Rml::String key;
		Rml::String value;
	};

	struct LiveRow
	{
		Rml::String type;
		Rml::String key;
		Rml::String indent;
		Rml::String offset;
		bool hasTwisty = false;
		bool expanded = false;
		std::vector<TypeToken> tokens;
		Rml::String realClass;
		Rml::String bitSuffix;
		Rml::String name;
		bool nameFaint = false;
		Rml::String label;
		Rml::String summary;
		Rml::String valueKind;
		Rml::String value;
		Rml::String numberType;
		std::vector<OptionView> options;
		std::vector<VectorField> fields;
		Rml::String color = "transparent";
	};

	struct ResultMember
	{
		Rml::String name;
		Rml::String offset;
		Rml::String kind;
		Rml::String type;
		bool selected = false;
	};

	struct ResultGroup
	{
		Rml::String structName;
		Rml::String kind;
		bool selected = false;
		std::vector<ResultMember> members;
	};

	struct Hop
	{
		const SampleData::Member* member = nullptr;
		std::string structName;
		bool viaArray = false;
	};

	struct HopView
	{
		int depth = 0;
		std::vector<TypeToken> tokens;
		Rml::String member;
		Rml::String offset;
		Rml::String className;
		bool inspectable = false;
		bool last = false;
	};

	struct PathView
	{
		Rml::String title;
		Rml::String via;
		Rml::String levels;
		bool expanded = false;
		std::vector<HopView> hops;
	};

	struct GraphEdge
	{
		const SampleData::Member* member = nullptr;
		std::string target;
		bool viaArray = false;
	};

	constexpr int indentStep = 18;
	constexpr int maximumDepth = 12;
	constexpr int shownArrayElements = 20;
	constexpr auto tickInterval = std::chrono::milliseconds(500);

	const std::set<std::string> genericGraphTargets{ "UObject", "UClass", "UStruct", "UField", "UFunction", "UEnum" };
	const std::set<std::string> inlineStructs{ "FVector", "FVector2D", "FRotator", "FLinearColor", "FQuat", "FGuid" };
	const std::set<std::string> numberTypes{ "float", "double", "int8_t", "uint8_t", "int16_t", "uint16_t", "int32_t", "uint32_t", "int64_t", "uint64_t" };
	const std::set<std::string> animatedMembers{
		"RelativeLocation",
		"ComponentVelocity",
		"RelativeRotation",
		"ControlRotation",
		"ReplicatedWorldTimeSeconds",
		"ReplicatedWorldTimeSecondsDouble",
		"RemainingTime",
	};

	std::vector<Inspector> inspectors;
	int activeIndex = -1;
	int inspectorCounter = 0;
	std::set<std::string> expanded;
	std::unordered_map<std::string, std::vector<double>> values;
	std::vector<std::pair<std::string, std::string>> animatedKeys;
	std::unordered_map<std::string, std::string> valueKinds;
	bool guessSuperClass = false;
	int tickCount = 0;
	Clock::time_point nextTickTime;

	std::vector<InspectorView> inspectorViews;
	std::vector<LiveRow> liveRows;
	Rml::String inspectorName;
	Rml::String inspectorClass;
	Rml::String inspectorKind;
	Rml::String inspectorOrigin;
	Rml::String inspectorAddress;

	Rml::String addTab = "offset";
	Rml::String addAddress;
	Rml::String addName;
	Rml::String addClassName;
	int addOffsetIndex = 0;
	Rml::String addDisplayName;
	Rml::String addError;
	std::vector<OptionView> offsetOptions;

	Rml::String searchQuery;
	std::vector<ResultGroup> resultGroups;
	Rml::String searchTargetStruct;
	Rml::String searchTargetMember;
	bool searchHasPaths = false;
	int expandedPath = 0;
	std::vector<std::vector<Hop>> foundPaths;
	std::vector<PathView> pathViews;

	Inspector* ActiveInspector()
	{
		if (activeIndex < 0 || activeIndex >= static_cast<int>(inspectors.size()))
			return nullptr;

		return &inspectors[static_cast<size_t>(activeIndex)];
	}

	Rml::String IndentStyle(const int depth)
	{
		return std::format("{}dp", depth * indentStep);
	}

	std::string FormatNumber(const double value, const std::string& typeName)
	{
		if (typeName != "float" && typeName != "double")
			return std::to_string(static_cast<int64_t>(value));

		auto text = std::format("{:.3f}", value);

		while (!text.empty() && text.back() == '0')
			text.pop_back();

		if (!text.empty() && text.back() == '.')
			text.pop_back();

		return text == "-0" || text.empty() ? "0" : text;
	}

	std::vector<double> InitialValue(const std::string& key, const SampleData::Member& member, const std::string& typeName)
	{
		const auto& live = SampleData::Live();
		const auto seed = SampleData::HashString(key);

		if (typeName == "FVector")
		{
			if (member.name == "RelativeLocation") return { -1240.5, 3180.25, 92.15 };

			if (member.name == "ComponentVelocity") return { 312.4, -48.2, 0 };

			if (member.name == "RelativeScale3D") return { 1, 1, 1 };

			return { 0, 0, 0 };
		}

		if (typeName == "FRotator")
		{
			if (member.name == "ControlRotation" || member.name == "TargetViewRotation") return { -6.2, 87.5, 0 };

			if (member.name == "RelativeRotation") return { 0, 87.5, 0 };

			return { 0, 0, 0 };
		}

		if (typeName == "FLinearColor") return { 0.9, 0.18, 0.12, 1 };

		if (member.bit >= 0 || typeName == "bool")
		{
			static const std::unordered_map<std::string, bool> knownFlags{
				{ "bHidden", false },
				{ "bCanBeDamaged", true },
				{ "bVisible", true },
				{ "bIsTargeting", false },
				{ "bReplicateMovement", true },
				{ "bIsEquipped", true },
				{ "bShowHUD", true },
			};

			const auto found = knownFlags.find(member.name);

			return { found != knownFlags.end() ? (found->second ? 1.0 : 0.0) : (seed % 3 == 0 ? 1.0 : 0.0) };
		}

		if (typeName == "float" || typeName == "double")
		{
			const auto found = live.floats.find(member.name);

			return { found != live.floats.end() ? found->second : (seed % 1000) / 10.0 };
		}

		if (typeName.find("int") != std::string::npos)
		{
			if (const auto found = live.integers.find(member.name); found != live.integers.end())
				return { static_cast<double>(found->second) };

			if (member.name == "InternalIndex")
				return { static_cast<double>(seed % 182334) };

			return { static_cast<double>(seed % 64) };
		}

		return { 0 };
	}

	std::vector<double>& LiveValue(const std::string& key, const SampleData::Member& member, const std::string& typeName)
	{
		auto found = values.find(key);

		if (found == values.end())
			found = values.emplace(key, InitialValue(key, member, typeName)).first;

		return found->second;
	}

	const SampleData::Enum* EnumForType(const std::string& type)
	{
		if (type.starts_with("TEnumAsByte<"))
			return SampleData::FindEnum(SampleData::TemplateArgument(type).value_or(type));

		return SampleData::FindEnum(type);
	}

	std::string ResolvedPointerClass(const std::string& declaredClass, const SampleData::Member& member, const int elementIndex)
	{
		if (!guessSuperClass)
			return declaredClass;

		const auto& live = SampleData::Live();

		if (elementIndex >= 0 && member.name == "Actors")
			return live.actorPool[static_cast<size_t>(elementIndex) % live.actorPool.size()];

		const auto found = live.realClasses.find(declaredClass);

		return found == live.realClasses.end() ? declaredClass : found->second;
	}

	Rml::String ColorCss(const std::vector<double>& color)
	{
		const auto toByte = [](const double channel)
		{ return static_cast<int>(std::round(std::clamp(channel, 0.0, 1.0) * 255.0)); };

		return std::format("#{:02x}{:02x}{:02x}{:02x}", toByte(color[0]), toByte(color[1]), toByte(color[2]), toByte(color[3]));
	}

	void FillValueCell(LiveRow& row, const std::string& key, const SampleData::Member& member, const std::string& typeName, const std::string& ownerName)
	{
		const auto kind = SampleData::MemberKind(member);
		const auto addressText = SampleData::ShortHex(SampleData::FakeAddress(key));

		if (kind == "bitfield" || typeName == "bool")
		{
			row.valueKind = "bool";
			row.value = LiveValue(key, member, "bool")[0] != 0.0 ? "true" : "false";
			return;
		}

		if (const auto* enumEntry = EnumForType(member.type))
		{
			static const std::unordered_map<std::string, int64_t> preferred{
				{ "Role", 2 },
				{ "RemoteRole", 3 },
				{ "MovementMode", 1 },
				{ "CurrentState", 0 },
				{ "Team", 1 },
				{ "NetDormancy", 1 },
			};

			if (!values.contains(key))
			{
				const auto found = preferred.find(member.name);
				values[key] = { static_cast<double>(found != preferred.end() ? found->second : 0) };
			}

			row.valueKind = "enum";
			row.value = std::to_string(static_cast<int64_t>(values[key][0]));

			for (const auto& item : enumEntry->items)
			{
				if (!item.name.ends_with("_MAX"))
					row.options.push_back({ item.name, std::to_string(item.value) });
			}

			return;
		}

		if (typeName == "FVector" || typeName == "FRotator")
		{
			const std::array<const char*, 3> labels = typeName == "FVector" ? std::array{ "X", "Y", "Z" } : std::array{ "P", "Y", "R" };
			const auto& vector = LiveValue(key, member, typeName);

			row.valueKind = "vector";

			for (size_t index = 0; index < labels.size(); index++)
				row.fields.push_back({ labels[index], key + "#" + std::to_string(index), FormatNumber(vector[index], "double") });

			if (animatedMembers.contains(member.name))
				animatedKeys.emplace_back(key, member.name);

			return;
		}

		if (typeName == "FLinearColor")
		{
			const auto& color = LiveValue(key, member, typeName);

			row.valueKind = "color";
			row.color = ColorCss(color);
			row.value = std::format("{:.2f}, {:.2f}, {:.2f}, {:.2f}", color[0], color[1], color[2], color[3]);
			return;
		}

		if (typeName == "FName")
		{
			const auto& live = SampleData::Live();

			std::string text = "None";

			if (const auto found = live.nameValues.find(member.name); found != live.nameValues.end())
				text = found->second;
			else if (member.name == "NamePrivate")
				text = SampleData::StripPrefix(ownerName) + "_" + std::to_string(SampleData::HashString(key) % 3000);

			row.valueKind = "string";
			row.value = "\"" + text + "\"";
			return;
		}

		if (typeName == "FString")
		{
			row.valueKind = "string";
			row.value = member.name == "PlayerNamePrivate" ? "\"Voidie\"" : "\"\"";
			return;
		}

		if (numberTypes.contains(typeName))
		{
			row.valueKind = "number";
			row.numberType = typeName;
			row.value = FormatNumber(LiveValue(key, member, typeName)[0], typeName);

			if (animatedMembers.contains(member.name))
				animatedKeys.emplace_back(key, member.name);

			return;
		}

		row.valueKind = "pointer";

		if (member.type.starts_with("TSet<"))
			row.value = std::format("Count: {} · {}", SampleData::HashString(key) % 16, addressText);
		else if (member.type.starts_with("TWeakObjectPtr<"))
			row.value = std::format("ObjectIndex {} · Serial {}", SampleData::HashString(key) % 182334, SampleData::HashString(key) % 9);
		else if (member.type.starts_with("TSubclassOf<") || member.type == "void*" || member.type == "void**")
			row.value = addressText;
		else if (member.type.ends_with('*'))
		{
			const bool isNull = SampleData::Live().nullPointers.contains(member.name);

			row.valueKind = isNull ? "null" : "pointer";
			row.value = isNull ? "nullptr" : addressText;
		}
		else if (SampleData::HasObject(typeName))
		{
			row.valueKind = "faint";
			row.value = "—";
		}
		else
		{
			row.valueKind = "faint";
			row.value = "not defined";
		}
	}

	void BuildStructRows(const std::string& structName, const std::string& keyPrefix, int depth);

	void BuildMemberRows(const SampleData::Member& member, const std::string& key, const int depth, const std::string& ownerName, const int elementIndex = -1)
	{
		const auto kind = SampleData::MemberKind(member);
		const bool isElement = elementIndex >= 0;

		LiveRow row{
			.type = "member",
			.key = key,
			.indent = IndentStyle(depth),
			.offset = isElement ? std::format("[{}]", elementIndex) : "+" + SampleData::Hex(member.offset) + (member.bit >= 0 ? ":" + std::to_string(member.bit) : ""),
			.name = member.name,
			.nameFaint = isElement,
		};

		const auto pointeeName = member.type.ends_with('*') ? member.type.substr(0, member.type.size() - 1) : std::string();

		if (kind == "pointer" && !pointeeName.empty() && SampleData::HasObject(pointeeName))
		{
			const bool isNull = !isElement && SampleData::Live().nullPointers.contains(member.name);
			const auto realClass = ResolvedPointerClass(pointeeName, member, elementIndex);
			const bool isExpanded = !isNull && expanded.contains(key);

			row.hasTwisty = !isNull;
			row.expanded = isExpanded;
			row.tokens = SampleData::TypeTokens(member.type);
			row.realClass = realClass != pointeeName ? "→ " + realClass : "";
			row.valueKind = isNull ? "null" : "address";
			row.value = isNull ? "nullptr" : SampleData::ShortHex(SampleData::FakeAddress(key));

			liveRows.push_back(std::move(row));

			if (isExpanded)
				BuildStructRows(realClass, key, depth + 1);

			return;
		}

		if (member.type.starts_with("TArray<"))
		{
			const auto& counts = SampleData::Live().arrayCounts;
			const auto countEntry = counts.find(member.name);
			const int count = countEntry != counts.end() ? countEntry->second : static_cast<int>(SampleData::HashString(key) % 5);
			const bool isExpanded = count > 0 && expanded.contains(key);

			row.hasTwisty = count > 0;
			row.expanded = isExpanded;
			row.tokens = SampleData::TypeTokens(member.type);
			row.valueKind = "pointer";
			row.value = std::format("Count: {} · {}", count, count ? SampleData::ShortHex(SampleData::FakeAddress(key + "/data")) : "nullptr");

			liveRows.push_back(std::move(row));

			if (!isExpanded)
				return;

			const auto elementType = SampleData::TemplateArgument(member.type).value_or(member.type);
			const int shownCount = std::min(count, expanded.contains(key + ":all") ? count : shownArrayElements);

			for (int index = 0; index < shownCount; index++)
			{
				auto element = member;
				element.type = elementType;
				element.offset = 0;
				element.bit = -1;

				BuildMemberRows(element, key + "[" + std::to_string(index) + "]", depth + 1, ownerName, index);
			}

			if (shownCount < count)
			{
				liveRows.push_back({
				    .type = "more",
				    .key = key + ":all",
				    .indent = IndentStyle(depth + 1),
				    .label = std::format("Show {} more elements", count - shownCount),
				});
			}

			return;
		}

		const auto& typeName = member.type;
		const auto* nestedStruct = SampleData::FindStruct(typeName);

		if (nestedStruct && !nestedStruct->isClass && !inlineStructs.contains(typeName))
		{
			const bool isExpanded = expanded.contains(key);
			const auto definedCount = std::ranges::count_if(nestedStruct->members, [](const SampleData::Member& nested)
			                                                { return !nested.missed; });

			row.hasTwisty = true;
			row.expanded = isExpanded;
			row.tokens = SampleData::TypeTokens(typeName);
			row.valueKind = "faint";
			row.value = std::format("{} members", definedCount);

			liveRows.push_back(std::move(row));

			if (isExpanded)
				BuildStructRows(typeName, key, depth + 1);

			return;
		}

		row.tokens = SampleData::TypeTokens(member.bit >= 0 ? "bool" : typeName);
		row.bitSuffix = member.bit >= 0 ? " : 1" : "";

		FillValueCell(row, key, member, typeName, ownerName);
		valueKinds[key] = row.valueKind;
		liveRows.push_back(std::move(row));
	}

	void BuildStructRows(const std::string& structName, const std::string& keyPrefix, const int depth)
	{
		const auto* structEntry = SampleData::FindStruct(structName);

		if (!structEntry || depth > maximumDepth)
		{
			liveRows.push_back({ .type = "message", .indent = IndentStyle(depth), .label = structEntry ? "Max recursion depth reached" : "Struct not found!" });
			return;
		}

		const auto chain = SampleData::SuperChain(*structEntry);

		for (const auto* chainStruct : chain)
		{
			const bool ownStruct = chainStruct == structEntry;
			const auto groupKey = keyPrefix + "/@" + chainStruct->name;

			if (chain.size() > 1)
			{
				const bool isExpanded = ownStruct ? !expanded.contains(groupKey + ":closed") : expanded.contains(groupKey);
				const auto definedCount = std::ranges::count_if(chainStruct->members, [](const SampleData::Member& member)
				                                                { return !member.missed; });

				liveRows.push_back({
				    .type = "super",
				    .key = ownStruct ? groupKey + ":closed" : groupKey,
				    .indent = IndentStyle(depth),
				    .hasTwisty = true,
				    .expanded = isExpanded,
				    .label = chainStruct->name,
				    .summary = std::format(
				        "{} members · {} – {}", definedCount, SampleData::ShortHex(SampleData::InheritedSize(*chainStruct)), SampleData::ShortHex(chainStruct->size)),
				});

				if (!isExpanded)
					continue;
			}

			for (const auto& member : chainStruct->members)
			{
				if (member.missed)
					continue;

				const auto key = keyPrefix + "/" + SampleData::Hex(member.offset) + (member.bit >= 0 ? ":" + std::to_string(member.bit) : "");

				BuildMemberRows(member, key, chain.size() > 1 ? depth + 1 : depth, structEntry->name);
			}
		}
	}

	void RefreshInspectors()
	{
		inspectorViews.clear();

		for (size_t index = 0; index < inspectors.size(); index++)
		{
			const auto& inspector = inspectors[index];
			const auto where = inspector.origin.empty() ? SampleData::ShortHex(inspector.address) : inspector.origin;

			inspectorViews.push_back({ inspector.name, inspector.className + " · " + where, static_cast<int>(index) == activeIndex });
		}
	}

	void RefreshRows()
	{
		liveRows.clear();
		animatedKeys.clear();
		valueKinds.clear();

		const auto* inspector = ActiveInspector();
		if (!inspector)
			return;

		inspectorName = inspector->name;
		inspectorClass = inspector->className;
		inspectorKind = inspector->origin.empty() ? "address" : "offset";
		inspectorOrigin = inspector->origin;
		inspectorAddress = SampleData::ShortHex(inspector->address);

		BuildStructRows(inspector->className, inspector->id, 0);
	}

	void RefreshAll()
	{
		RefreshInspectors();
		RefreshRows();

		State::Model().DirtyAllVariables();
	}

	std::vector<GraphEdge> GraphEdges(const std::string& structName)
	{
		const auto* structEntry = SampleData::FindStruct(structName);
		if (!structEntry)
			return {};

		const auto& realClasses = SampleData::Live().realClasses;
		std::vector<GraphEdge> edges;

		for (const auto* chainStruct : SampleData::SuperChain(*structEntry))
		{
			for (const auto& member : chainStruct->members)
			{
				if (member.missed)
					continue;

				std::string target;
				bool viaArray = false;

				if (member.type.ends_with('*'))
					target = member.type.substr(0, member.type.size() - 1);

				if (member.type.starts_with("TArray<") && member.type.ends_with("*>"))
				{
					target = SampleData::TemplateArgument(member.type).value_or("");

					if (!target.empty())
						target.pop_back();

					viaArray = true;
				}

				const auto* memberStruct = SampleData::FindStruct(member.type);

				if (target.empty() && memberStruct && !memberStruct->isClass && !inlineStructs.contains(member.type))
					target = member.type;

				if (target.empty() || genericGraphTargets.contains(target) || !SampleData::FindStruct(target))
					continue;

				edges.push_back({ &member, target, viaArray });

				if (const auto realClass = realClasses.find(target); realClass != realClasses.end())
					edges.push_back({ &member, realClass->second, viaArray });
			}
		}

		return edges;
	}

	bool StructIsA(const std::string& structName, const std::string& targetName)
	{
		const auto* structEntry = SampleData::FindStruct(structName);
		if (!structEntry)
			return false;

		return std::ranges::any_of(SampleData::SuperChain(*structEntry), [&targetName](const SampleData::Struct* chainStruct)
		                           { return chainStruct->name == targetName; });
	}

	std::vector<std::vector<Hop>> FindPaths(const std::string& rootName, const std::string& targetName)
	{
		constexpr size_t maximumPaths = 8;
		constexpr size_t maximumHops = 6;
		constexpr int maximumVisits = 3;

		struct QueueEntry
		{
			std::string structName;
			std::vector<Hop> hops;
		};

		std::vector<std::vector<Hop>> paths;
		std::set<std::string> pathKeys;
		std::deque<QueueEntry> queue{ { rootName, {} } };
		std::unordered_map<std::string, int> visits;

		while (!queue.empty() && paths.size() < maximumPaths)
		{
			auto current = std::move(queue.front());
			queue.pop_front();

			if (!current.hops.empty() && StructIsA(current.structName, targetName))
			{
				std::string pathKey;

				for (const auto& hop : current.hops)
					pathKey += hop.member->name + (hop.viaArray ? "[]" : "") + ">";

				if (pathKeys.insert(pathKey).second)
					paths.push_back(std::move(current.hops));

				continue;
			}

			if (current.hops.size() >= maximumHops)
				continue;

			for (const auto& edge : GraphEdges(current.structName))
			{
				const bool alreadyVisited = std::ranges::any_of(current.hops, [&edge](const Hop& hop)
				                                                { return hop.structName == edge.target; });

				if (alreadyVisited || edge.target == rootName)
					continue;

				auto& visitCount = visits[edge.target];
				if (visitCount >= maximumVisits)
					continue;

				visitCount++;

				auto hops = current.hops;
				hops.push_back({ edge.member, edge.target, edge.viaArray });

				queue.push_back({ edge.target, std::move(hops) });
			}
		}

		if (StructIsA(rootName, targetName))
			paths.insert(paths.begin(), std::vector<Hop>{});

		std::ranges::stable_sort(paths, {}, &std::vector<Hop>::size);
		return paths;
	}

	std::vector<const SampleData::Struct*> ReachableStructs(const std::string& rootName)
	{
		std::vector<std::string> order{ rootName };
		std::set<std::string> seen{ rootName };

		for (size_t index = 0; index < order.size(); index++)
		{
			for (const auto& edge : GraphEdges(order[index]))
			{
				if (seen.insert(edge.target).second)
					order.push_back(edge.target);
			}
		}

		std::vector<const SampleData::Struct*> structs;

		for (const auto& name : order)
		{
			if (const auto* structEntry = SampleData::FindStruct(name))
				structs.push_back(structEntry);
		}

		return structs;
	}

	void RefreshSearchResults()
	{
		constexpr size_t maximumGroups = 40;

		resultGroups.clear();

		const auto* inspector = ActiveInspector();
		const auto query = Rml::StringUtilities::ToLower(Rml::StringUtilities::StripWhitespace(searchQuery));

		if (!inspector || query.empty())
			return;

		for (const auto* structEntry : ReachableStructs(inspector->className))
		{
			ResultGroup group{
				.structName = structEntry->name,
				.kind = structEntry->isClass ? "class" : "struct",
				.selected = searchTargetStruct == structEntry->name && searchTargetMember.empty(),
			};

			for (const auto& member : structEntry->members)
			{
				if (member.missed || Rml::StringUtilities::ToLower(member.name).find(query) == std::string::npos)
					continue;

				group.members.push_back({
				    .name = member.name,
				    .offset = "+" + SampleData::Hex(member.offset),
				    .kind = SampleData::MemberKind(member),
				    .type = member.type,
				    .selected = searchTargetStruct == structEntry->name && searchTargetMember == member.name,
				});
			}

			const bool nameMatches = Rml::StringUtilities::ToLower(structEntry->name).find(query) != std::string::npos;

			if (nameMatches || !group.members.empty())
				resultGroups.push_back(std::move(group));

			if (resultGroups.size() >= maximumGroups)
				break;
		}
	}

	void RefreshPaths()
	{
		pathViews.clear();

		const auto* inspector = ActiveInspector();
		if (!inspector || !searchHasPaths)
			return;

		const SampleData::Member* targetMember = nullptr;

		if (!searchTargetMember.empty())
		{
			if (const auto* targetStruct = SampleData::FindStruct(searchTargetStruct))
			{
				const auto found = std::ranges::find(targetStruct->members, searchTargetMember, &SampleData::Member::name);

				if (found != targetStruct->members.end())
					targetMember = &*found;
			}
		}

		for (size_t pathIndex = 0; pathIndex < foundPaths.size(); pathIndex++)
		{
			const auto& hops = foundPaths[pathIndex];

			PathView view{
				.title = std::format("Path {}", pathIndex + 1),
				.levels = std::format("{} {}", hops.size(), hops.size() == 1 ? "level" : "levels"),
				.expanded = expandedPath == static_cast<int>(pathIndex),
			};

			view.via = inspector->name;

			for (const auto& hop : hops)
				view.via += " → " + hop.member->name + (hop.viaArray ? "[i]" : "");

			if (targetMember)
				view.via += " → " + targetMember->name;

			for (size_t hopIndex = 0; hopIndex < hops.size(); hopIndex++)
			{
				const auto& hop = hops[hopIndex];

				view.hops.push_back({
				    .depth = static_cast<int>(hopIndex) + 1,
				    .tokens = SampleData::TypeTokens(hop.member->type),
				    .member = hop.member->name,
				    .offset = "+" + SampleData::Hex(hop.member->offset),
				    .className = hop.structName,
				    .inspectable = hop.member->type.ends_with('*') || hop.viaArray,
				    .last = hopIndex + 1 == hops.size() && !targetMember,
				});
			}

			if (targetMember)
			{
				view.hops.push_back({
				    .depth = static_cast<int>(hops.size()) + 1,
				    .tokens = SampleData::TypeTokens(targetMember->type),
				    .member = targetMember->name,
				    .offset = "+" + SampleData::Hex(targetMember->offset),
				    .last = true,
				});
			}

			pathViews.push_back(std::move(view));
		}
	}

	std::vector<const SampleData::Offset*> LiveOffsets()
	{
		std::vector<const SampleData::Offset*> offsets;

		for (const auto& offset : SampleData::Offsets())
		{
			if (std::ranges::find(offset.flags, "OFFSET_LIVE_EDITOR") != offset.flags.end())
				offsets.push_back(&offset);
		}

		return offsets;
	}

	void AddInspector(Inspector inspector)
	{
		inspector.id = "inspector" + std::to_string(++inspectorCounter);

		inspectors.push_back(std::move(inspector));
		activeIndex = static_cast<int>(inspectors.size()) - 1;

		State::CloseDialog();
		RefreshAll();
	}

	void OpenAddInspector(const Rml::String& tab, const Rml::String& address, const Rml::String& name, const Rml::String& className)
	{
		addTab = tab;
		addAddress = address;
		addName = name;
		addClassName = className;
		addOffsetIndex = 0;
		addDisplayName.clear();
		addError.clear();

		offsetOptions.clear();

		const auto offsets = LiveOffsets();

		for (size_t index = 0; index < offsets.size(); index++)
			offsetOptions.push_back({ offsets[index]->name, std::to_string(index) });

		State::OpenDialog("add-inspector");
		State::Model().DirtyAllVariables();
	}

	void ConfirmInspector()
	{
		if (addTab == "address")
		{
			auto digits = Rml::StringUtilities::StripWhitespace(addAddress);

			if (digits.starts_with("0x") || digits.starts_with("0X"))
				digits = digits.substr(2);

			const bool isHex = !digits.empty() && std::ranges::all_of(digits, [](const char character)
			                                                          { return std::isxdigit(static_cast<unsigned char>(character)); });

			if (!isHex)
			{
				addError = "Only hexadecimal characters are supported.";
				State::Dirty("add_error");
				return;
			}

			Logger::Log(LogLevel::Info, "LIVE", "Looking for %s...", addName.c_str());

			static const std::array guessedClasses{ "AShooterCharacter", "AShooterPlayerController", "UWorld" };

			const auto lastDigit = std::stoi(std::string(1, digits.back()), nullptr, 16);
			const auto className = addClassName.empty() ? std::string(guessedClasses[static_cast<size_t>(lastDigit) % guessedClasses.size()]) : addClassName;

			AddInspector({ .name = addName, .className = className, .address = std::stoull(digits.substr(0, 15), nullptr, 16) });
			return;
		}

		const auto offsets = LiveOffsets();
		if (addOffsetIndex < 0 || addOffsetIndex >= static_cast<int>(offsets.size()))
			return;

		const auto* offset = offsets[static_cast<size_t>(addOffsetIndex)];

		AddInspector({
		    .name = addDisplayName.empty() ? "UWorld" : addDisplayName,
		    .className = "UWorld",
		    .address = SampleData::FakeAddress(offset->name),
		    .origin = offset->name + "->",
		});
	}

	void TickValues()
	{
		tickCount++;

		bool changed = false;
		const double tick = tickCount;

		for (const auto& [key, memberName] : animatedKeys)
		{
			auto found = values.find(key);
			if (found == values.end())
				continue;

			auto& value = found->second;

			if (memberName == "RelativeLocation")
				value = { value[0] + std::sin(tick / 3.0) * 18.0, value[1] + std::cos(tick / 4.0) * 14.0, value[2] };
			else if (memberName == "ComponentVelocity")
				value = { std::sin(tick / 3.0) * 340.0, std::cos(tick / 4.0) * 260.0, 0.0 };
			else if (memberName == "RelativeRotation" || memberName == "ControlRotation")
				value[1] = std::fmod(value[1] + 3.5, 360.0);
			else if (memberName == "ReplicatedWorldTimeSeconds" || memberName == "ReplicatedWorldTimeSecondsDouble")
				value[0] += 0.5;
			else if (memberName == "RemainingTime" && tickCount % 2 == 0)
				value[0] = std::max(0.0, value[0] - 1.0);
			else
				continue;

			changed = true;
		}

		if (!changed)
			return;

		RefreshRows();
		State::Dirty("live_rows");
	}

	Rml::String ArgumentString(const Rml::VariantList& arguments, const size_t index)
	{
		return index < arguments.size() ? arguments[index].Get<Rml::String>() : Rml::String();
	}

	int ArgumentInt(const Rml::VariantList& arguments, const size_t index)
	{
		return index < arguments.size() ? arguments[index].Get<int>() : -1;
	}

	bool HasValueKind(const std::string& key, const std::string_view valueKind)
	{
		const auto found = valueKinds.find(key);

		return found != valueKinds.end() && found->second == valueKind;
	}

	void StoreEditedValue(const std::string& key, const std::string& text)
	{
		const auto separator = key.rfind('#');
		const auto valueKey = separator == std::string::npos ? key : key.substr(0, separator);
		const size_t valueIndex = separator == std::string::npos ? 0 : std::stoul(key.substr(separator + 1));

		if (!HasValueKind(valueKey, separator == std::string::npos ? "number" : "vector"))
			return;

		const auto found = values.find(valueKey);
		if (found == values.end() || valueIndex >= found->second.size())
			return;

		char* parseEnd = nullptr;
		const double parsed = std::strtod(text.c_str(), &parseEnd);

		if (parseEnd != text.c_str())
			found->second[valueIndex] = parsed;
	}

	void LiveAction(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& arguments)
	{
		const auto action = ArgumentString(arguments, 0);

		if (action == "toggle")
		{
			const auto key = ArgumentString(arguments, 1);

			if (!expanded.erase(key))
				expanded.insert(key);

			RefreshRows();
			State::Dirty("live_rows");
		}
		else if (action == "select_inspector")
		{
			activeIndex = ArgumentInt(arguments, 1);
			RefreshAll();
		}
		else if (action == "remove_inspector")
		{
			event.StopPropagation();

			const int index = ArgumentInt(arguments, 1);
			if (index < 0 || index >= static_cast<int>(inspectors.size()))
				return;

			inspectors.erase(inspectors.begin() + index);
			activeIndex = std::min(activeIndex, static_cast<int>(inspectors.size()) - 1);

			RefreshAll();
		}
		else if (action == "open_in_sdk")
		{
			const auto className = inspectorClass;

			State::SetScreen("editor");
			EditorWindow::OpenObject(className);
		}
		else if (action == "set_value")
			StoreEditedValue(ArgumentString(arguments, 1), ArgumentString(arguments, 2));
		else if (action == "set_bool")
		{
			const auto key = ArgumentString(arguments, 1);
			const double checkedValue = ArgumentString(arguments, 2).empty() ? 0.0 : 1.0;

			auto found = values.find(key);
			if (!HasValueKind(key, "bool") || found == values.end() || found->second[0] == checkedValue)
				return;

			found->second[0] = checkedValue;

			RefreshRows();
			State::Dirty("live_rows");
		}
		else if (action == "set_enum")
		{
			const auto key = ArgumentString(arguments, 1);
			const auto selectedValue = ArgumentString(arguments, 2);

			if (!HasValueKind(key, "enum") || selectedValue.empty())
				return;

			if (auto found = values.find(key); found != values.end())
				found->second[0] = std::strtod(selectedValue.c_str(), nullptr);
		}
		else if (action == "add_inspector")
			OpenAddInspector("offset", {}, {}, {});
		else if (action == "inspector_tab")
		{
			addTab = ArgumentString(arguments, 1);
			addError.clear();

			State::Dirty("add_tab");
			State::Dirty("add_error");
		}
		else if (action == "confirm_inspector")
			ConfirmInspector();
		else if (action == "open_search")
		{
			if (inspectors.empty())
				return;

			searchQuery.clear();
			searchTargetStruct.clear();
			searchTargetMember.clear();
			searchHasPaths = false;
			expandedPath = 0;
			foundPaths.clear();

			RefreshSearchResults();
			RefreshPaths();

			State::OpenDialog("live-search");
			State::Model().DirtyAllVariables();
		}
		else if (action == "pick_target")
		{
			searchTargetStruct = ArgumentString(arguments, 1);
			searchTargetMember = ArgumentString(arguments, 2);
			expandedPath = 0;
			foundPaths = FindPaths(ActiveInspector()->className, searchTargetStruct);
			searchHasPaths = true;

			RefreshSearchResults();
			RefreshPaths();
			State::Model().DirtyAllVariables();
		}
		else if (action == "toggle_path")
		{
			const int index = ArgumentInt(arguments, 1);

			expandedPath = expandedPath == index ? -1 : index;

			RefreshPaths();
			State::Dirty("path_views");
		}
		else if (action == "inspect_hop")
		{
			const auto name = ArgumentString(arguments, 1);
			const auto address = SampleData::ShortHex(SampleData::FakeAddress(ActiveInspector()->id + "/" + name));

			OpenAddInspector("address", address, name, ArgumentString(arguments, 2));
		}
	}

	void RegisterTypes(Rml::DataModelConstructor& constructor)
	{
		if (auto handle = constructor.RegisterStruct<InspectorView>())
		{
			handle.RegisterMember("name", &InspectorView::name);
			handle.RegisterMember("sub", &InspectorView::sub);
			handle.RegisterMember("selected", &InspectorView::selected);
		}

		if (auto handle = constructor.RegisterStruct<OptionView>())
		{
			handle.RegisterMember("name", &OptionView::name);
			handle.RegisterMember("value", &OptionView::value);
		}

		if (auto handle = constructor.RegisterStruct<VectorField>())
		{
			handle.RegisterMember("label", &VectorField::label);
			handle.RegisterMember("key", &VectorField::key);
			handle.RegisterMember("value", &VectorField::value);
		}

		constructor.RegisterArray<std::vector<OptionView>>();
		constructor.RegisterArray<std::vector<VectorField>>();

		if (auto handle = constructor.RegisterStruct<LiveRow>())
		{
			handle.RegisterMember("type", &LiveRow::type);
			handle.RegisterMember("key", &LiveRow::key);
			handle.RegisterMember("indent", &LiveRow::indent);
			handle.RegisterMember("offset", &LiveRow::offset);
			handle.RegisterMember("has_twisty", &LiveRow::hasTwisty);
			handle.RegisterMember("expanded", &LiveRow::expanded);
			handle.RegisterMember("tokens", &LiveRow::tokens);
			handle.RegisterMember("real_class", &LiveRow::realClass);
			handle.RegisterMember("bit_suffix", &LiveRow::bitSuffix);
			handle.RegisterMember("name", &LiveRow::name);
			handle.RegisterMember("name_faint", &LiveRow::nameFaint);
			handle.RegisterMember("label", &LiveRow::label);
			handle.RegisterMember("summary", &LiveRow::summary);
			handle.RegisterMember("value_kind", &LiveRow::valueKind);
			handle.RegisterMember("value", &LiveRow::value);
			handle.RegisterMember("number_type", &LiveRow::numberType);
			handle.RegisterMember("options", &LiveRow::options);
			handle.RegisterMember("fields", &LiveRow::fields);
			handle.RegisterMember("color", &LiveRow::color);
		}

		if (auto handle = constructor.RegisterStruct<ResultMember>())
		{
			handle.RegisterMember("name", &ResultMember::name);
			handle.RegisterMember("offset", &ResultMember::offset);
			handle.RegisterMember("kind", &ResultMember::kind);
			handle.RegisterMember("type", &ResultMember::type);
			handle.RegisterMember("selected", &ResultMember::selected);
		}

		constructor.RegisterArray<std::vector<ResultMember>>();

		if (auto handle = constructor.RegisterStruct<ResultGroup>())
		{
			handle.RegisterMember("struct_name", &ResultGroup::structName);
			handle.RegisterMember("kind", &ResultGroup::kind);
			handle.RegisterMember("selected", &ResultGroup::selected);
			handle.RegisterMember("members", &ResultGroup::members);
		}

		if (auto handle = constructor.RegisterStruct<HopView>())
		{
			handle.RegisterMember("depth", &HopView::depth);
			handle.RegisterMember("tokens", &HopView::tokens);
			handle.RegisterMember("member", &HopView::member);
			handle.RegisterMember("offset", &HopView::offset);
			handle.RegisterMember("class_name", &HopView::className);
			handle.RegisterMember("inspectable", &HopView::inspectable);
			handle.RegisterMember("last", &HopView::last);
		}

		constructor.RegisterArray<std::vector<HopView>>();

		if (auto handle = constructor.RegisterStruct<PathView>())
		{
			handle.RegisterMember("title", &PathView::title);
			handle.RegisterMember("via", &PathView::via);
			handle.RegisterMember("levels", &PathView::levels);
			handle.RegisterMember("expanded", &PathView::expanded);
			handle.RegisterMember("hops", &PathView::hops);
		}

		constructor.RegisterArray<std::vector<InspectorView>>();
		constructor.RegisterArray<std::vector<LiveRow>>();
		constructor.RegisterArray<std::vector<ResultGroup>>();
		constructor.RegisterArray<std::vector<PathView>>();
	}
}

void LiveWindow::Bind(Rml::DataModelConstructor& constructor)
{
	RegisterTypes(constructor);

	constructor.Bind("inspectors", &inspectorViews);
	constructor.Bind("live_rows", &liveRows);
	constructor.Bind("guess_super_class", &guessSuperClass);
	constructor.BindFunc("has_inspector", [](Rml::Variant& value)
	                     { value = ActiveInspector() != nullptr; });
	constructor.BindFunc("inspector_count", [](Rml::Variant& value)
	                     { value = static_cast<int>(inspectors.size()); });
	constructor.Bind("inspector_name", &inspectorName);
	constructor.Bind("inspector_class", &inspectorClass);
	constructor.Bind("inspector_kind", &inspectorKind);
	constructor.Bind("inspector_origin", &inspectorOrigin);
	constructor.Bind("inspector_address", &inspectorAddress);

	constructor.Bind("add_tab", &addTab);
	constructor.Bind("add_address", &addAddress);
	constructor.Bind("add_name", &addName);
	constructor.Bind("add_offset_index", &addOffsetIndex);
	constructor.Bind("add_display_name", &addDisplayName);
	constructor.Bind("add_error", &addError);
	constructor.Bind("offset_options", &offsetOptions);
	constructor.BindFunc(
	    "can_add_inspector",
	    [](Rml::Variant& value)
	    { value = addTab == "address" ? addAddress.size() >= 4 && addName.size() >= 4 : !LiveOffsets().empty(); });

	constructor.BindFunc(
	    "offset_leads_to",
	    [](Rml::Variant& value)
	    {
		    const auto offsets = LiveOffsets();
		    if (addOffsetIndex < 0 || addOffsetIndex >= static_cast<int>(offsets.size()))
			    return;

		    const auto baseAddress = std::stoull(SampleData::GetProject().baseAddress, nullptr, 16);

		    value = SampleData::ShortHex(baseAddress + offsets[static_cast<size_t>(addOffsetIndex)]->value);
	    });

	constructor.BindFunc(
	    "offset_points_to",
	    [](Rml::Variant& value)
	    {
		    const auto offsets = LiveOffsets();
		    if (addOffsetIndex < 0 || addOffsetIndex >= static_cast<int>(offsets.size()))
			    return;

		    value = SampleData::ShortHex(SampleData::FakeAddress(offsets[static_cast<size_t>(addOffsetIndex)]->name));
	    });

	constructor.Bind("search_query", &searchQuery);
	constructor.Bind("result_groups", &resultGroups);
	constructor.Bind("search_has_paths", &searchHasPaths);
	constructor.Bind("search_target", &searchTargetStruct);
	constructor.Bind("path_views", &pathViews);

	constructor.BindEventCallback("live", &LiveAction);
}

void LiveWindow::Update(Rml::DataModelHandle model)
{
	if (model.IsVariableDirty("search_query"))
	{
		RefreshSearchResults();
		model.DirtyVariable("result_groups");
	}

	if (model.IsVariableDirty("add_offset_index"))
	{
		model.DirtyVariable("offset_leads_to");
		model.DirtyVariable("offset_points_to");
	}

	if (model.IsVariableDirty("add_address") || model.IsVariableDirty("add_name") || model.IsVariableDirty("add_tab"))
		model.DirtyVariable("can_add_inspector");

	if (State::screen != "live")
		return;

	const auto now = Clock::now();

	if (now < nextTickTime)
		return;

	nextTickTime = now + tickInterval;
	TickValues();
}

void LiveWindow::Refresh()
{
	RefreshAll();
}

void LiveWindow::ToggleGuessClass()
{
	guessSuperClass = !guessSuperClass;

	RefreshAll();
}
