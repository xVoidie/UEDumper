#include "Apps/Desktop/Windows/EditorWindow.hpp"

#include "Core/Base/Logger.hpp"
#include "Apps/Desktop/SampleData.hpp"
#include "Apps/Desktop/State.hpp"

#include <RmlUi/Core/Event.h>
#include <RmlUi/Core/StringUtilities.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <format>
#include <unordered_map>

namespace
{
	using SampleData::TypeToken;

	struct HistoryEntry
	{
		std::string kind;
		std::string item;
	};

	struct Tab
	{
		std::string packageName;
		std::string kind;
		std::string item;
		std::vector<HistoryEntry> history;
		int historyIndex = -1;
		std::string find;
	};

	struct PackageRow
	{
		Rml::String name;
		int count = 0;
		bool selected = false;
	};

	struct TabView
	{
		Rml::String name;
		bool selected = false;
	};

	struct DetailView
	{
		Rml::String label;
		Rml::String value;
		Rml::String note;
		Rml::String copyValue;
		Rml::String copyToast;
	};

	struct SegmentView
	{
		Rml::String left;
		Rml::String width;
		Rml::String kind;
	};

	struct MemberView
	{
		int index = 0;
		Rml::String offset;
		Rml::String name;
		Rml::String kind;
		Rml::String size;
		std::vector<TypeToken> tokens;
		bool missed = false;
		bool edited = false;
		bool unknownBit = false;
		bool match = false;
	};

	struct EnumItemView
	{
		Rml::String name;
		Rml::String value;
		bool faint = false;
	};

	struct ParamView
	{
		Rml::String name;
		Rml::String kind;
		std::vector<TypeToken> tokens;
		bool out = false;
	};

	struct PrototypeLine
	{
		std::vector<TypeToken> tokens;
	};

	struct EntryView
	{
		Rml::String kind;
		bool standalone = false;
		Rml::String title;
		Rml::String openName;
		Rml::String copyName;
		Rml::String structName;
		int editedCount = 0;
		int missedCount = 0;
		std::vector<Rml::String> chain;
		Rml::String fullName;
		Rml::String underlyingType;
		std::vector<Rml::String> flags;
		std::vector<DetailView> details;
		bool hasLayout = false;
		Rml::String inheritedWidth;
		Rml::String inheritedLabel;
		Rml::String sizeLabel;
		std::vector<SegmentView> segments;
		std::vector<MemberView> members;
		Rml::String emptyText;
		std::vector<EnumItemView> items;
		std::vector<PrototypeLine> prototype;
		std::vector<ParamView> params;
	};

	struct KindTabView
	{
		Rml::String key;
		Rml::String label;
		int count = 0;
		bool selected = false;
	};

	struct ContentsRow
	{
		Rml::String type;
		Rml::String id;
		Rml::String label;
		bool function = false;
		bool empty = false;
		bool selected = false;
	};

	struct OverrideSubtype
	{
		bool has = false;
		bool clickable = false;
		Rml::String propertyType;
		Rml::String propertyName;
	};

	struct OverrideRow
	{
		bool clickable = false;
		Rml::String propertyType;
		Rml::String propertyName;
		OverrideSubtype firstSubtype;
		OverrideSubtype secondSubtype;
		Rml::String name;
		Rml::String bit = "0";
		Rml::String offset;
		Rml::String size;
	};

	constexpr std::array kindKeys{ "structs", "classes", "functions", "enums" };

	std::vector<Tab> tabs;
	int activeTabIndex = -1;
	std::string contentsKind = "classes";

	Rml::String packageFilter;
	std::vector<PackageRow> packageRows;
	Rml::String packageCountText;

	std::vector<TabView> tabViews;
	bool canGoBack = false;
	bool canGoForward = false;
	Rml::String crumbPackage;
	Rml::String crumbKind;
	Rml::String crumbCurrent;
	bool crumbHasObject = false;
	Rml::String findText;
	bool findEnabled = false;
	Rml::String findCount;

	std::vector<EntryView> entries;
	Rml::String viewerEmptyTitle;
	Rml::String viewerEmptyText;

	Rml::String contentsTitle;
	std::vector<KindTabView> kindTabs;
	Rml::String contentsFilter;
	std::vector<ContentsRow> contentsRows;

	bool packageMenuVisible = false;
	Rml::String packageMenuName;
	Rml::String packageMenuSummary;
	Rml::String packageMenuLeft = "0px";
	Rml::String packageMenuTop = "0px";

	Rml::String editStructName;
	int editMemberIndex = -1;
	Rml::String editTitle;
	Rml::String bitName;
	Rml::String bitPlaceholder;
	bool bitIsBool = true;
	Rml::String editError;
	std::vector<OverrideRow> overrideRows;
	bool useSubtypes = false;
	bool useTwoSubtypes = false;

	Rml::String kindLabel(const std::string& kind)
	{
		if (kind == "classes") return "Classes";

		if (kind == "structs") return "Structs";

		if (kind == "functions") return "Functions";

		return "Enums";
	}

	Rml::String lowercase(const Rml::String& text)
	{
		return Rml::StringUtilities::ToLower(text);
	}

	Tab* activeTab()
	{
		if (activeTabIndex < 0 || activeTabIndex >= static_cast<int>(tabs.size()))
			return nullptr;

		return &tabs[static_cast<size_t>(activeTabIndex)];
	}

	size_t kindCount(const SampleData::Package& packageEntry, const std::string& kind)
	{
		if (kind == "classes") return packageEntry.classes.size();

		if (kind == "structs") return packageEntry.structs.size();

		if (kind == "functions") return packageEntry.functions.size();

		return packageEntry.enums.size();
	}

	std::string firstItemOf(const SampleData::Package& packageEntry, const std::string& kind)
	{
		if (kind == "classes") return packageEntry.classes.front().name;

		if (kind == "structs") return packageEntry.structs.front().name;

		if (kind == "functions") return packageEntry.functions.front().key;

		return packageEntry.enums.front().name;
	}

	std::string kindOfObject(const std::string& name)
	{
		if (const auto* structEntry = SampleData::findStruct(name))
			return structEntry->isClass ? "classes" : "structs";

		if (SampleData::findEnum(name))
			return "enums";

		return "functions";
	}

	void navigateTab(Tab& tab, const std::string& kind, const std::string& item)
	{
		tab.kind = kind;
		tab.item = item;

		if (tab.historyIndex >= 0)
		{
			const auto& current = tab.history[static_cast<size_t>(tab.historyIndex)];

			if (current.kind == kind && current.item == item)
				return;
		}

		tab.history.resize(static_cast<size_t>(tab.historyIndex + 1));
		tab.history.push_back({ kind, item });
		tab.historyIndex = static_cast<int>(tab.history.size()) - 1;
	}

	bool memberMatches(const SampleData::Member& member, const std::string& query)
	{
		if (query.empty())
			return false;

		const auto lowerQuery = lowercase(query);

		return lowercase(member.name).find(lowerQuery) != std::string::npos ||
		       lowercase(member.type).find(lowerQuery) != std::string::npos;
	}

	DetailView detail(const Rml::String& label, const Rml::String& value, const Rml::String& copyValue = {}, const Rml::String& copyToast = {})
	{
		return { .label = label, .value = value, .note = {}, .copyValue = copyValue, .copyToast = copyToast };
	}

	EntryView structEntryView(const SampleData::Struct& structEntry, const Tab& tab, const bool standalone)
	{
		const auto chain = SampleData::superChain(structEntry);
		const auto inherited = SampleData::inheritedSize(structEntry);

		EntryView view{
			.kind = structEntry.isClass ? "class" : "struct",
			.standalone = standalone,
			.title = structEntry.name,
			.openName = structEntry.name,
			.copyName = structEntry.name,
			.structName = structEntry.name,
			.fullName = structEntry.fullName,
		};

		for (size_t index = 0; index + 1 < chain.size(); index++)
			view.chain.push_back(chain[index]->name);

		auto sizeDetail = detail("Size", SampleData::shortHex(structEntry.size));
		sizeDetail.note = "(" + SampleData::formatCount(structEntry.size) + ")";

		view.details.push_back(sizeDetail);
		view.details.push_back(detail("Own range", SampleData::shortHex(inherited) + " – " + SampleData::shortHex(structEntry.size)));
		view.details.push_back(detail("Address", SampleData::shortHex(structEntry.address), SampleData::shortHex(structEntry.address), "Copied address"));
		view.details.push_back(detail(structEntry.isClass ? "Class index" : "Struct index", "#" + std::to_string(structEntry.index)));

		if (structEntry.size > 0)
		{
			const double size = structEntry.size;

			view.hasLayout = true;
			view.inheritedWidth = std::format("{:.3f}%", inherited / size * 100.0);
			view.inheritedLabel = inherited ? "inherited to " + SampleData::shortHex(inherited) : "";
			view.sizeLabel = SampleData::shortHex(structEntry.size);

			for (const auto& member : structEntry.members)
			{
				view.segments.push_back({
				    .left = std::format("{:.3f}%", member.offset / size * 100.0),
				    .width = std::format("{:.3f}%", std::max(member.size / size * 100.0, 0.15)),
				    .kind = SampleData::memberKind(member),
				});
			}
		}

		for (size_t index = 0; index < structEntry.members.size(); index++)
		{
			const auto& member = structEntry.members[index];
			const bool isBit = member.bit >= 0;

			view.editedCount += member.edited ? 1 : 0;
			view.missedCount += member.missed ? 1 : 0;

			view.members.push_back({
			    .index = static_cast<int>(index),
			    .offset = isBit ? SampleData::hex(member.offset) + ":" + std::to_string(member.bit) : SampleData::hex(member.offset),
			    .name = isBit ? member.name + " : 1" : member.name,
			    .kind = SampleData::memberKind(member),
			    .size = SampleData::shortHex(member.size),
			    .tokens = member.missed ? std::vector<TypeToken>{ { "unsigned char", "faint" } } : SampleData::typeTokens(member.type),
			    .missed = member.missed,
			    .edited = member.edited,
			    .unknownBit = member.missed && isBit,
			    .match = memberMatches(member, tab.find),
			});
		}

		if (structEntry.members.empty())
		{
			view.emptyText = "No members of its own";

			if (inherited)
				view.emptyText += ". Everything up to " + SampleData::shortHex(inherited) + " comes from " + structEntry.superName;

			view.emptyText += ".";
		}

		return view;
	}

	EntryView enumEntryView(const SampleData::Enum& enumEntry, const bool standalone)
	{
		EntryView view{
			.kind = "enum",
			.standalone = standalone,
			.title = enumEntry.name,
			.openName = enumEntry.name,
			.copyName = enumEntry.name,
			.fullName = enumEntry.fullName,
			.underlyingType = enumEntry.type,
		};

		view.details.push_back(detail("Items", std::to_string(enumEntry.items.size())));
		view.details.push_back(detail("Address", SampleData::shortHex(enumEntry.address), SampleData::shortHex(enumEntry.address), "Copied address"));
		view.details.push_back(detail("Enum index", "#" + std::to_string(enumEntry.index)));

		for (size_t index = 0; index < enumEntry.items.size(); index++)
		{
			const auto& item = enumEntry.items[index];
			const bool isLast = index + 1 == enumEntry.items.size();

			view.items.push_back({ item.name, std::to_string(item.value), isLast && item.name.ends_with("_MAX") });
		}

		return view;
	}

	void appendTokens(std::vector<TypeToken>& tokens, std::vector<TypeToken> appended)
	{
		tokens.insert(tokens.end(), std::make_move_iterator(appended.begin()), std::make_move_iterator(appended.end()));
	}

	std::vector<TypeToken> parameterTokens(const SampleData::Parameter& parameter)
	{
		auto tokens = SampleData::typeTokens(parameter.type);

		if (parameter.out)
			tokens.push_back({ "&", "faint" });

		tokens.push_back({ " ", "plain" });
		tokens.push_back({ parameter.name, "muted" });

		return tokens;
	}

	std::vector<PrototypeLine> prototypeLines(const SampleData::Function& functionEntry)
	{
		std::vector<TypeToken> head = SampleData::typeTokens(functionEntry.returnType);

		head.push_back({ " ", "plain" });
		head.push_back({ functionEntry.owner, SampleData::hasObject(functionEntry.owner) ? "link" : "plain" });
		head.push_back({ "::", "faint" });
		head.push_back({ functionEntry.name, "fn" });
		head.push_back({ "(", "faint" });

		if (functionEntry.params.size() <= 1)
		{
			if (!functionEntry.params.empty())
				appendTokens(head, parameterTokens(functionEntry.params.front()));

			head.push_back({ ");", "faint" });
			return { { std::move(head) } };
		}

		std::vector<PrototypeLine> lines{ { std::move(head) } };

		for (size_t index = 0; index < functionEntry.params.size(); index++)
		{
			std::vector<TypeToken> line{ { "    ", "plain" } };

			appendTokens(line, parameterTokens(functionEntry.params[index]));

			if (index + 1 < functionEntry.params.size())
				line.push_back({ ",", "faint" });

			lines.push_back({ std::move(line) });
		}

		lines.push_back({ { { ");", "faint" } } });
		return lines;
	}

	EntryView functionEntryView(const SampleData::Function& functionEntry, const bool standalone)
	{
		EntryView view{
			.kind = "function",
			.standalone = standalone,
			.title = functionEntry.owner + "::" + functionEntry.name,
			.openName = functionEntry.key,
			.copyName = functionEntry.name,
			.fullName = functionEntry.fullName,
			.flags = functionEntry.flags,
			.prototype = prototypeLines(functionEntry),
		};

		const auto offsetText = SampleData::hex(functionEntry.binaryOffset, 6);

		view.details.push_back(detail("Offset in binary", offsetText, offsetText, "Copied offset"));
		view.details.push_back(detail("Address", SampleData::shortHex(functionEntry.address), SampleData::shortHex(functionEntry.address), "Copied address"));
		view.details.push_back(detail("Function index", "#" + std::to_string(functionEntry.index)));

		for (const auto& parameter : functionEntry.params)
		{
			const SampleData::Member asMember{ .type = parameter.type };

			view.params.push_back({ parameter.name, SampleData::memberKind(asMember), SampleData::typeTokens(parameter.type), parameter.out });
		}

		return view;
	}

	void refreshPackages()
	{
		const auto query = lowercase(Rml::StringUtilities::StripWhitespace(packageFilter));
		const auto* tab = activeTab();
		const auto& packages = SampleData::packages();

		packageRows.clear();

		for (const auto& packageEntry : packages)
		{
			if (!query.empty() && lowercase(packageEntry.name).find(query) == std::string::npos)
				continue;

			packageRows.push_back({ packageEntry.name, static_cast<int>(packageEntry.itemCount()), tab && tab->packageName == packageEntry.name });
		}

		packageCountText = packageRows.size() == packages.size() ? SampleData::formatCount(packages.size()) : SampleData::formatCount(packageRows.size()) + " of " + SampleData::formatCount(packages.size());
	}

	void refreshTabs()
	{
		tabViews.clear();

		for (size_t index = 0; index < tabs.size(); index++)
			tabViews.push_back({ tabs[index].packageName, static_cast<int>(index) == activeTabIndex });
	}

	void refreshViewer()
	{
		entries.clear();
		viewerEmptyTitle.clear();
		viewerEmptyText.clear();

		const auto* tab = activeTab();
		if (!tab)
			return;

		const auto* packageEntry = SampleData::findPackage(tab->packageName);
		if (!packageEntry)
			return;

		canGoBack = tab->historyIndex > 0;
		canGoForward = tab->historyIndex < static_cast<int>(tab->history.size()) - 1;
		crumbPackage = tab->packageName;
		crumbKind = kindLabel(tab->kind);
		crumbHasObject = !tab->item.empty();
		crumbCurrent = tab->item.empty() ? "All " + lowercase(crumbKind) : tab->item;
		findEnabled = tab->kind == "classes" || tab->kind == "structs";
		findText = tab->find;

		const bool standalone = !tab->item.empty();

		if (tab->kind == "classes" || tab->kind == "structs")
		{
			const auto& structs = tab->kind == "classes" ? packageEntry->classes : packageEntry->structs;

			for (const auto& structEntry : structs)
			{
				if (!standalone || structEntry.name == tab->item)
					entries.push_back(structEntryView(structEntry, *tab, standalone));
			}
		}
		else if (tab->kind == "enums")
		{
			for (const auto& enumEntry : packageEntry->enums)
			{
				if (!standalone || enumEntry.name == tab->item)
					entries.push_back(enumEntryView(enumEntry, standalone));
			}
		}
		else
		{
			for (const auto& functionEntry : packageEntry->functions)
			{
				if (!standalone || functionEntry.key == tab->item)
					entries.push_back(functionEntryView(functionEntry, standalone));
			}
		}

		int matchCount = 0;

		for (const auto& entry : entries)
			matchCount += static_cast<int>(std::ranges::count_if(entry.members, [](const MemberView& member)
			                                                     { return member.match; }));

		findCount = tab->find.empty() ? "" : matchCount ? std::to_string(matchCount) + " found"
		                                                : "None";

		if (entries.empty())
		{
			viewerEmptyTitle = "No " + lowercase(kindLabel(tab->kind));
			viewerEmptyText = tab->packageName + " has no " + lowercase(kindLabel(tab->kind)) + ".";
		}
	}

	void refreshContents()
	{
		kindTabs.clear();
		contentsRows.clear();

		const auto* tab = activeTab();
		if (!tab)
			return;

		const auto* packageEntry = SampleData::findPackage(tab->packageName);
		if (!packageEntry)
			return;

		contentsTitle = packageEntry->name;

		for (const auto* kind : kindKeys)
			kindTabs.push_back({ kind, kindLabel(kind), static_cast<int>(kindCount(*packageEntry, kind)), contentsKind == kind });

		const auto query = lowercase(Rml::StringUtilities::StripWhitespace(contentsFilter));
		const bool sameKind = tab->kind == contentsKind;

		contentsRows.push_back({
		    .type = "show-all",
		    .id = {},
		    .label = "All " + lowercase(kindLabel(contentsKind)),
		    .function = false,
		    .empty = false,
		    .selected = sameKind && tab->item.empty(),
		});

		const auto matches = [&query](const std::string& text)
		{ return query.empty() || lowercase(text).find(query) != std::string::npos; };

		if (contentsKind == "functions")
		{
			std::string lastOwner;

			for (const auto& functionEntry : packageEntry->functions)
			{
				if (!matches(functionEntry.name) && !matches(functionEntry.owner))
					continue;

				if (functionEntry.owner != lastOwner)
				{
					contentsRows.push_back({ .type = "group", .label = functionEntry.owner });
					lastOwner = functionEntry.owner;
				}

				contentsRows.push_back({
				    .type = "item",
				    .id = functionEntry.key,
				    .label = functionEntry.name,
				    .function = true,
				    .selected = sameKind && tab->item == functionEntry.key,
				});
			}

			return;
		}

		if (contentsKind == "enums")
		{
			for (const auto& enumEntry : packageEntry->enums)
			{
				if (matches(enumEntry.name))
					contentsRows.push_back({ .type = "item", .id = enumEntry.name, .label = enumEntry.name, .selected = sameKind && tab->item == enumEntry.name });
			}

			return;
		}

		const auto& structs = contentsKind == "classes" ? packageEntry->classes : packageEntry->structs;

		for (const auto& structEntry : structs)
		{
			if (!matches(structEntry.name))
				continue;

			contentsRows.push_back({
			    .type = "item",
			    .id = structEntry.name,
			    .label = structEntry.name,
			    .empty = structEntry.members.empty(),
			    .selected = sameKind && tab->item == structEntry.name,
			});
		}
	}

	void refreshAll()
	{
		refreshPackages();
		refreshTabs();
		refreshViewer();
		refreshContents();

		State::model().DirtyAllVariables();
	}

	void openPackage(const std::string& packageName, const std::string& kind = {}, const std::string& item = {})
	{
		const auto* packageEntry = SampleData::findPackage(packageName);
		if (!packageEntry)
			return;

		if (packageEntry->itemCount() == 0)
		{
			Logger::log(LogLevel::Warning, "PACKAGE", "failed to open package: package is empty!");
			return;
		}

		auto tabIterator = std::ranges::find(tabs, packageName, &Tab::packageName);

		if (tabIterator == tabs.end())
		{
			const auto firstKind = *std::ranges::find_if(kindKeys, [packageEntry](const char* kindKey)
			                                             { return kindCount(*packageEntry, kindKey) > 0; });

			Tab tab{ .packageName = packageName };
			navigateTab(tab, firstKind, firstItemOf(*packageEntry, firstKind));

			tabs.push_back(std::move(tab));
			tabIterator = std::prev(tabs.end());
		}

		if (!kind.empty())
			navigateTab(*tabIterator, kind, item);

		activeTabIndex = static_cast<int>(std::distance(tabs.begin(), tabIterator));
		contentsKind = tabIterator->kind;
		contentsFilter.clear();

		refreshAll();
	}

	Rml::String argumentString(const Rml::VariantList& arguments, const size_t index)
	{
		return index < arguments.size() ? arguments[index].Get<Rml::String>() : Rml::String();
	}

	int argumentInt(const Rml::VariantList& arguments, const size_t index)
	{
		return index < arguments.size() ? arguments[index].Get<int>() : -1;
	}

	SampleData::Struct* editableStruct(const std::string& name)
	{
		return const_cast<SampleData::Struct*>(SampleData::findStruct(name));
	}

	OverrideRow newOverrideRow(const SampleData::Member& member)
	{
		return { .offset = std::format("{:X}", member.offset) };
	}

	void openEditDialog(const std::string& structName, const int memberIndex, const bool bitDialog)
	{
		const auto* structEntry = SampleData::findStruct(structName);
		if (!structEntry || memberIndex < 0 || memberIndex >= static_cast<int>(structEntry->members.size()))
			return;

		const auto& member = structEntry->members[static_cast<size_t>(memberIndex)];

		editStructName = structName;
		editMemberIndex = memberIndex;
		editError.clear();

		if (bitDialog)
		{
			editTitle = SampleData::hex(member.offset) + ":" + std::to_string(member.bit);
			bitName.clear();
			bitPlaceholder = member.name;
			bitIsBool = true;

			State::openDialog("edit-bit");
		}
		else
		{
			editTitle = structName + " · " + member.name + " at " + SampleData::hex(member.offset) + ", " + SampleData::shortHex(member.size) + " bytes";
			overrideRows = { newOverrideRow(member) };
			useSubtypes = false;
			useTwoSubtypes = false;

			State::openDialog("edit-member");
		}

		State::model().DirtyAllVariables();
	}

	bool isValidIdentifier(const std::string& name)
	{
		if (name.empty() || std::isdigit(static_cast<unsigned char>(name.front())))
			return false;

		return std::ranges::all_of(name, [](const char character)
		                           { return std::isalnum(static_cast<unsigned char>(character)) || character == '_'; });
	}

	std::optional<uint32_t> parseHex(const std::string& text)
	{
		const auto trimmed = Rml::StringUtilities::StripWhitespace(text);

		if (trimmed.empty() || !std::ranges::all_of(trimmed, [](const char character)
		                                            { return std::isxdigit(static_cast<unsigned char>(character)); }))
			return std::nullopt;

		return static_cast<uint32_t>(std::stoul(trimmed, nullptr, 16));
	}

	void applyBitName()
	{
		auto* structEntry = editableStruct(editStructName);
		if (!structEntry)
			return;

		auto& member = structEntry->members[static_cast<size_t>(editMemberIndex)];
		const auto name = Rml::StringUtilities::StripWhitespace(bitName);

		if (!isValidIdentifier(name))
		{
			editError = "Use a valid C++ name.";
			State::dirty("edit_error");
			return;
		}

		member.name = name;
		member.missed = false;
		member.edited = true;
		member.type = bitIsBool ? "bool" : "uint8_t";

		Logger::log(LogLevel::Info, "EDITWINDOW", "Renamed bit %s:%d in %s to %s", SampleData::hex(member.offset).c_str(), member.bit, structEntry->name.c_str(), name.c_str());

		State::closeDialog();
		refreshAll();
	}

	SampleData::Member unknownMember(const uint32_t offset, const uint32_t size, int& unknownCounter)
	{
		return {
			.offset = offset,
			.type = "unsigned char",
			.name = std::format("UnknownData{:02}_6[{}]", unknownCounter++, SampleData::shortHex(size)),
			.size = size,
			.missed = true,
		};
	}

	void applyOverride()
	{
		auto* structEntry = editableStruct(editStructName);
		if (!structEntry)
			return;

		const auto member = structEntry->members[static_cast<size_t>(editMemberIndex)];
		const auto fail = [](const Rml::String& message)
		{
			editError = message;
			State::dirty("edit_error");
		};

		if (overrideRows.empty())
		{
			fail("Add at least one member.");
			return;
		}

		std::vector<SampleData::Member> replacements;

		for (const auto& row : overrideRows)
		{
			if (row.propertyType.empty() || row.propertyName.empty() || row.name.empty())
			{
				fail("Every member needs a property type, property name and name.");
				return;
			}

			const auto offset = parseHex(row.offset);
			const auto size = parseHex(row.size);

			if (!offset || !size || *size == 0)
			{
				fail("Offset and size need to be hexadecimal numbers.");
				return;
			}

			if (*offset < member.offset || *offset + *size > member.offset + member.size)
			{
				fail(row.name + " doesn't fit in " + SampleData::hex(member.offset) + " – " + SampleData::hex(member.offset + member.size) + ".");
				return;
			}

			const bool isPointer = row.propertyType == "ObjectProperty" || row.propertyType == "ClassProperty";

			replacements.push_back({ .offset = *offset, .type = row.propertyName + (isPointer ? "*" : ""), .name = row.name, .size = *size, .edited = true });
		}

		std::ranges::sort(replacements, {}, &SampleData::Member::offset);

		std::vector<SampleData::Member> filled;
		uint32_t cursor = member.offset;
		int unknownCounter = static_cast<int>(std::ranges::count_if(structEntry->members, &SampleData::Member::missed));

		for (auto& replacement : replacements)
		{
			if (replacement.offset > cursor)
				filled.push_back(unknownMember(cursor, replacement.offset - cursor, unknownCounter));

			cursor = replacement.offset + replacement.size;
			filled.push_back(std::move(replacement));
		}

		if (const uint32_t end = member.offset + member.size; cursor < end)
			filled.push_back(unknownMember(cursor, end - cursor, unknownCounter));

		const auto position = structEntry->members.begin() + editMemberIndex;

		structEntry->members.erase(position);
		structEntry->members.insert(structEntry->members.begin() + editMemberIndex, filled.begin(), filled.end());

		Logger::log(
		    LogLevel::Info, "EDITWINDOW", "Overrode %s in %s with %zu member%s", member.name.c_str(), structEntry->name.c_str(), replacements.size(),
		    replacements.size() == 1 ? "" : "s");

		State::closeDialog();
		refreshAll();
		State::showToast("Members defined. Save changes to write StructDefinitions.h");
	}

	void editorAction(Rml::DataModelHandle, Rml::Event& event, const Rml::VariantList& arguments)
	{
		const auto action = argumentString(arguments, 0);

		if (action == "back" || action == "forward")
			EditorWindow::stepHistory(action == "back" ? -1 : 1);
		else if (action == "open_package")
			openPackage(argumentString(arguments, 1));
		else if (action == "open_object")
		{
			const auto name = argumentString(arguments, 1);

			if (SampleData::hasObject(name) || SampleData::findFunction(name))
				EditorWindow::openObject(name);
		}
		else if (action == "select_tab")
		{
			activeTabIndex = argumentInt(arguments, 1);

			if (const auto* tab = activeTab())
				contentsKind = tab->kind;

			contentsFilter.clear();
			refreshAll();
		}
		else if (action == "close_tab")
		{
			event.StopPropagation();

			const int index = argumentInt(arguments, 1);
			if (index < 0 || index >= static_cast<int>(tabs.size()))
				return;

			tabs.erase(tabs.begin() + index);

			if (activeTabIndex >= static_cast<int>(tabs.size()) || activeTabIndex > index)
				activeTabIndex--;

			if (activeTabIndex == -1 && !tabs.empty())
				activeTabIndex = 0;

			if (const auto* tab = activeTab())
				contentsKind = tab->kind;

			refreshAll();
		}
		else if (action == "show_all")
		{
			if (auto* tab = activeTab())
			{
				const auto kind = argumentString(arguments, 1);

				navigateTab(*tab, kind, {});
				contentsKind = kind;
				refreshAll();
			}
		}
		else if (action == "select_item")
		{
			if (auto* tab = activeTab())
			{
				navigateTab(*tab, argumentString(arguments, 1), argumentString(arguments, 2));
				refreshAll();
			}
		}
		else if (action == "contents_kind")
		{
			const auto kind = argumentString(arguments, 1);
			const auto* tab = activeTab();
			const auto* packageEntry = tab ? SampleData::findPackage(tab->packageName) : nullptr;

			if (packageEntry && kindCount(*packageEntry, kind) > 0)
			{
				contentsKind = kind;
				contentsFilter.clear();
				refreshAll();
			}
		}
		else if (action == "edit_member" || action == "edit_bit")
			openEditDialog(argumentString(arguments, 1), argumentInt(arguments, 2), action == "edit_bit");
		else if (action == "add_override_row")
		{
			const auto* structEntry = SampleData::findStruct(editStructName);

			if (structEntry)
				overrideRows.push_back(newOverrideRow(structEntry->members[static_cast<size_t>(editMemberIndex)]));

			State::dirty("override_rows");
		}
		else if (action == "remove_override_row")
		{
			const int index = argumentInt(arguments, 1);

			if (index >= 0 && index < static_cast<int>(overrideRows.size()))
				overrideRows.erase(overrideRows.begin() + index);

			State::dirty("override_rows");
		}
		else if (action == "apply_override")
			applyOverride();
		else if (action == "apply_bit")
			applyBitName();
		else if (action == "save_package")
		{
			EditorWindow::closePackageMenu();
			State::runProcessing("Saving package", { "Saving package " + packageMenuName + "...", "Saved " + packageMenuName + ".h" });
		}
		else if (action == "copy_package_name")
		{
			EditorWindow::closePackageMenu();
			State::copyText(packageMenuName, "Copied package name");
		}
	}

	void packageMenu(Rml::DataModelHandle model, Rml::Event& event, const Rml::VariantList& arguments)
	{
		if (event.GetParameter<int>("button", 0) != 1)
			return;

		const auto* packageEntry = SampleData::findPackage(argumentString(arguments, 0));
		if (!packageEntry)
			return;

		packageMenuVisible = true;
		packageMenuName = packageEntry->name;
		packageMenuSummary = std::format(
		    "{} classes · {} structs · {} functions · {} enums", packageEntry->classes.size(), packageEntry->structs.size(), packageEntry->functions.size(),
		    packageEntry->enums.size());

		packageMenuLeft = std::format("{}px", static_cast<int>(event.GetParameter<float>("mouse_x", 0.0f)));
		packageMenuTop = std::format("{}px", static_cast<int>(event.GetParameter<float>("mouse_y", 0.0f)));

		model.DirtyVariable("package_menu_visible");
		model.DirtyVariable("package_menu_name");
		model.DirtyVariable("package_menu_summary");
		model.DirtyVariable("package_menu_left");
		model.DirtyVariable("package_menu_top");
	}

	void registerTypes(Rml::DataModelConstructor& constructor)
	{
		if (auto handle = constructor.RegisterStruct<PackageRow>())
		{
			handle.RegisterMember("name", &PackageRow::name);
			handle.RegisterMember("count", &PackageRow::count);
			handle.RegisterMember("selected", &PackageRow::selected);
		}

		if (auto handle = constructor.RegisterStruct<TabView>())
		{
			handle.RegisterMember("name", &TabView::name);
			handle.RegisterMember("selected", &TabView::selected);
		}

		if (auto handle = constructor.RegisterStruct<DetailView>())
		{
			handle.RegisterMember("label", &DetailView::label);
			handle.RegisterMember("value", &DetailView::value);
			handle.RegisterMember("note", &DetailView::note);
			handle.RegisterMember("copy_value", &DetailView::copyValue);
			handle.RegisterMember("copy_toast", &DetailView::copyToast);
		}

		if (auto handle = constructor.RegisterStruct<SegmentView>())
		{
			handle.RegisterMember("left", &SegmentView::left);
			handle.RegisterMember("width", &SegmentView::width);
			handle.RegisterMember("kind", &SegmentView::kind);
		}

		if (auto handle = constructor.RegisterStruct<MemberView>())
		{
			handle.RegisterMember("index", &MemberView::index);
			handle.RegisterMember("offset", &MemberView::offset);
			handle.RegisterMember("name", &MemberView::name);
			handle.RegisterMember("kind", &MemberView::kind);
			handle.RegisterMember("size", &MemberView::size);
			handle.RegisterMember("tokens", &MemberView::tokens);
			handle.RegisterMember("missed", &MemberView::missed);
			handle.RegisterMember("edited", &MemberView::edited);
			handle.RegisterMember("unknown_bit", &MemberView::unknownBit);
			handle.RegisterMember("match", &MemberView::match);
		}

		if (auto handle = constructor.RegisterStruct<EnumItemView>())
		{
			handle.RegisterMember("name", &EnumItemView::name);
			handle.RegisterMember("value", &EnumItemView::value);
			handle.RegisterMember("faint", &EnumItemView::faint);
		}

		if (auto handle = constructor.RegisterStruct<ParamView>())
		{
			handle.RegisterMember("name", &ParamView::name);
			handle.RegisterMember("kind", &ParamView::kind);
			handle.RegisterMember("tokens", &ParamView::tokens);
			handle.RegisterMember("out", &ParamView::out);
		}

		if (auto handle = constructor.RegisterStruct<PrototypeLine>())
			handle.RegisterMember("tokens", &PrototypeLine::tokens);

		constructor.RegisterArray<std::vector<DetailView>>();
		constructor.RegisterArray<std::vector<SegmentView>>();
		constructor.RegisterArray<std::vector<MemberView>>();
		constructor.RegisterArray<std::vector<EnumItemView>>();
		constructor.RegisterArray<std::vector<ParamView>>();
		constructor.RegisterArray<std::vector<PrototypeLine>>();

		if (auto handle = constructor.RegisterStruct<EntryView>())
		{
			handle.RegisterMember("kind", &EntryView::kind);
			handle.RegisterMember("standalone", &EntryView::standalone);
			handle.RegisterMember("title", &EntryView::title);
			handle.RegisterMember("open_name", &EntryView::openName);
			handle.RegisterMember("copy_name", &EntryView::copyName);
			handle.RegisterMember("struct_name", &EntryView::structName);
			handle.RegisterMember("edited_count", &EntryView::editedCount);
			handle.RegisterMember("missed_count", &EntryView::missedCount);
			handle.RegisterMember("chain", &EntryView::chain);
			handle.RegisterMember("full_name", &EntryView::fullName);
			handle.RegisterMember("underlying_type", &EntryView::underlyingType);
			handle.RegisterMember("flags", &EntryView::flags);
			handle.RegisterMember("details", &EntryView::details);
			handle.RegisterMember("has_layout", &EntryView::hasLayout);
			handle.RegisterMember("inherited_width", &EntryView::inheritedWidth);
			handle.RegisterMember("inherited_label", &EntryView::inheritedLabel);
			handle.RegisterMember("size_label", &EntryView::sizeLabel);
			handle.RegisterMember("segments", &EntryView::segments);
			handle.RegisterMember("members", &EntryView::members);
			handle.RegisterMember("empty_text", &EntryView::emptyText);
			handle.RegisterMember("items", &EntryView::items);
			handle.RegisterMember("prototype", &EntryView::prototype);
			handle.RegisterMember("params", &EntryView::params);
		}

		if (auto handle = constructor.RegisterStruct<KindTabView>())
		{
			handle.RegisterMember("key", &KindTabView::key);
			handle.RegisterMember("label", &KindTabView::label);
			handle.RegisterMember("count", &KindTabView::count);
			handle.RegisterMember("selected", &KindTabView::selected);
		}

		if (auto handle = constructor.RegisterStruct<ContentsRow>())
		{
			handle.RegisterMember("type", &ContentsRow::type);
			handle.RegisterMember("id", &ContentsRow::id);
			handle.RegisterMember("label", &ContentsRow::label);
			handle.RegisterMember("function", &ContentsRow::function);
			handle.RegisterMember("empty", &ContentsRow::empty);
			handle.RegisterMember("selected", &ContentsRow::selected);
		}

		if (auto handle = constructor.RegisterStruct<OverrideSubtype>())
		{
			handle.RegisterMember("has", &OverrideSubtype::has);
			handle.RegisterMember("clickable", &OverrideSubtype::clickable);
			handle.RegisterMember("property_type", &OverrideSubtype::propertyType);
			handle.RegisterMember("property_name", &OverrideSubtype::propertyName);
		}

		if (auto handle = constructor.RegisterStruct<OverrideRow>())
		{
			handle.RegisterMember("clickable", &OverrideRow::clickable);
			handle.RegisterMember("property_type", &OverrideRow::propertyType);
			handle.RegisterMember("property_name", &OverrideRow::propertyName);
			handle.RegisterMember("first", &OverrideRow::firstSubtype);
			handle.RegisterMember("second", &OverrideRow::secondSubtype);
			handle.RegisterMember("name", &OverrideRow::name);
			handle.RegisterMember("bit", &OverrideRow::bit);
			handle.RegisterMember("offset", &OverrideRow::offset);
			handle.RegisterMember("size", &OverrideRow::size);
		}

		constructor.RegisterArray<std::vector<PackageRow>>();
		constructor.RegisterArray<std::vector<TabView>>();
		constructor.RegisterArray<std::vector<EntryView>>();
		constructor.RegisterArray<std::vector<KindTabView>>();
		constructor.RegisterArray<std::vector<ContentsRow>>();
		constructor.RegisterArray<std::vector<OverrideRow>>();
	}
}

void EditorWindow::bind(Rml::DataModelConstructor& constructor)
{
	registerTypes(constructor);

	constructor.Bind("package_filter", &packageFilter);
	constructor.Bind("package_rows", &packageRows);
	constructor.Bind("package_count_text", &packageCountText);

	constructor.Bind("editor_tabs", &tabViews);
	constructor.BindFunc("has_tab", [](Rml::Variant& value)
	                     { value = activeTab() != nullptr; });
	constructor.Bind("can_back", &canGoBack);
	constructor.Bind("can_forward", &canGoForward);
	constructor.Bind("crumb_package", &crumbPackage);
	constructor.Bind("crumb_kind", &crumbKind);
	constructor.Bind("crumb_current", &crumbCurrent);
	constructor.Bind("crumb_has_object", &crumbHasObject);
	constructor.BindFunc("crumb_kind_key", [](Rml::Variant& value)
	                     { value = activeTab() ? activeTab()->kind : Rml::String(); });
	constructor.Bind("find_text", &findText);
	constructor.Bind("find_enabled", &findEnabled);
	constructor.Bind("find_count", &findCount);

	constructor.Bind("entries", &entries);
	constructor.Bind("viewer_empty_title", &viewerEmptyTitle);
	constructor.Bind("viewer_empty_text", &viewerEmptyText);

	constructor.Bind("contents_title", &contentsTitle);
	constructor.Bind("kind_tabs", &kindTabs);
	constructor.Bind("contents_filter", &contentsFilter);
	constructor.Bind("contents_rows", &contentsRows);
	constructor.BindFunc("contents_placeholder", [](Rml::Variant& value)
	                     { value = "Filter " + lowercase(kindLabel(contentsKind)); });
	constructor.BindFunc("contents_kind", [](Rml::Variant& value)
	                     { value = Rml::String(contentsKind); });

	constructor.BindFunc(
	    "contents_all_count",
	    [](Rml::Variant& value)
	    {
		    const auto* tab = activeTab();
		    const auto* packageEntry = tab ? SampleData::findPackage(tab->packageName) : nullptr;

		    value = packageEntry ? static_cast<int>(kindCount(*packageEntry, contentsKind)) : 0;
	    });

	constructor.Bind("package_menu_visible", &packageMenuVisible);
	constructor.Bind("package_menu_name", &packageMenuName);
	constructor.Bind("package_menu_summary", &packageMenuSummary);
	constructor.Bind("package_menu_left", &packageMenuLeft);
	constructor.Bind("package_menu_top", &packageMenuTop);

	constructor.Bind("edit_title", &editTitle);
	constructor.Bind("edit_struct", &editStructName);
	constructor.Bind("edit_error", &editError);
	constructor.Bind("bit_name", &bitName);
	constructor.Bind("bit_placeholder", &bitPlaceholder);
	constructor.Bind("bit_is_bool", &bitIsBool);
	constructor.Bind("override_rows", &overrideRows);
	constructor.Bind("use_subtypes", &useSubtypes);
	constructor.Bind("use_two_subtypes", &useTwoSubtypes);

	constructor.BindEventCallback("editor", &editorAction);
	constructor.BindEventCallback("package_menu", &packageMenu);
}

void EditorWindow::update(Rml::DataModelHandle model)
{
	if (model.IsVariableDirty("package_filter"))
	{
		refreshPackages();

		model.DirtyVariable("package_rows");
		model.DirtyVariable("package_count_text");
	}

	if (model.IsVariableDirty("contents_filter"))
	{
		refreshContents();

		model.DirtyVariable("contents_rows");
	}

	if (model.IsVariableDirty("find_text"))
	{
		if (auto* tab = activeTab(); tab && tab->find != findText)
		{
			tab->find = findText;

			refreshViewer();

			model.DirtyVariable("entries");
			model.DirtyVariable("find_count");
		}
	}
}

void EditorWindow::reset()
{
	tabs.clear();
	activeTabIndex = -1;
	contentsKind = "classes";
	packageFilter.clear();
	contentsFilter.clear();
	packageMenuVisible = false;

	refreshAll();
}

void EditorWindow::openObject(const std::string& name)
{
	const auto* packageEntry = SampleData::packageOf(name);

	if (!packageEntry)
	{
		Logger::log(LogLevel::Info, "PACKAGEWINDOW", "%s not found! Searching for name is case-sensitive!", name.c_str());
		return;
	}

	openPackage(packageEntry->name, kindOfObject(name), name);
}

void EditorWindow::stepHistory(const int direction)
{
	auto* tab = activeTab();
	if (!tab)
		return;

	const int targetIndex = tab->historyIndex + direction;
	if (targetIndex < 0 || targetIndex >= static_cast<int>(tab->history.size()))
		return;

	tab->historyIndex = targetIndex;
	tab->kind = tab->history[static_cast<size_t>(targetIndex)].kind;
	tab->item = tab->history[static_cast<size_t>(targetIndex)].item;
	contentsKind = tab->kind;

	refreshAll();
}

bool EditorWindow::closePackageMenu()
{
	if (!packageMenuVisible)
		return false;

	packageMenuVisible = false;
	State::dirty("package_menu_visible");
	return true;
}
