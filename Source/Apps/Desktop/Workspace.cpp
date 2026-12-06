#include "Apps/Desktop/Workspace.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <ranges>
#include <set>

namespace
{
	constexpr uint64_t outParameterFlag = 0x100;

	Workspace::Project project;
	std::vector<Workspace::Package> packages;
	std::vector<Workspace::Offset> offsets;
	Workspace::LiveSettings liveSettings;

	const std::unordered_set<std::string> primitiveWords{
		"bool",
		"char",
		"unsigned",
		"void",
		"float",
		"double",
		"int",
		"int8_t",
		"uint8_t",
		"int16_t",
		"uint16_t",
		"int32_t",
		"uint32_t",
		"int64_t",
		"uint64_t",
	};

	const std::unordered_set<std::string> templateWords{
		"TArray",
		"TSet",
		"TMap",
		"TPair",
		"TEnumAsByte",
		"TWeakObjectPtr",
		"TSubclassOf",
		"TSoftObjectPtr",
		"TSoftClassPtr",
		"TLazyObjectPtr",
		"TScriptInterface",
		"TFieldPath",
	};

	const std::unordered_set<std::string> builtinTypes{
		"FName",
		"FString",
		"FText",
		"FField",
	};

	std::unordered_map<std::string_view, const Workspace::Struct*> structsByName;
	std::unordered_map<std::string_view, const Workspace::Enum*> enumsByName;
	std::unordered_map<std::string_view, const Workspace::Function*> functionsByKey;
	std::unordered_map<std::string_view, const Workspace::Package*> packagesByObject;
	std::unordered_map<std::string_view, const Workspace::Package*> packagesByName;

	Workspace::Struct ConvertStruct(const Reflection::Struct& source, const int index)
	{
		Workspace::Struct structEntry{
			.isClass = source.isClass,
			.name = source.cppName,
			.superName = source.supers.empty() ? std::string() : source.supers.front()->cppName,
			.size = static_cast<uint32_t>(source.maxSize),
			.index = index,
			.address = source.memoryAddress,
			.fullName = source.fullName,
		};

		structEntry.members.reserve(source.cookedMembers.size());

		for (size_t memberIndex = 0; memberIndex < source.cookedMembers.size(); memberIndex++)
		{
			const auto& member = source.CookedMember(memberIndex);

			structEntry.members.push_back({
			    .offset = static_cast<uint32_t>(member.offset),
			    .bit = member.isBit ? member.bitOffset : -1,
			    .type = member.type.ToCpp(false),
			    .name = member.name,
			    .size = static_cast<uint32_t>(member.size),
			    .missed = member.missed,
			    .edited = member.userEdited,
			});
		}

		return structEntry;
	}

	Workspace::Enum ConvertEnum(const Reflection::Enum& source, const int index)
	{
		Workspace::Enum enumEntry{
			.name = source.cppName,
			.type = source.type,
			.index = index,
			.address = source.memoryAddress,
			.fullName = source.fullName,
		};

		for (const auto& [name, value] : source.members)
			enumEntry.items.push_back({ name, value });

		return enumEntry;
	}

	Workspace::Function ConvertFunction(const Reflection::Function& source, const int index)
	{
		Workspace::Function functionEntry{
			.owner = source.owningStruct ? source.owningStruct->cppName : std::string(),
			.name = source.cppName,
			.returnType = source.returnType.ToCpp(false),
			.index = index,
			.address = source.memoryAddress,
			.binaryOffset = source.binaryOffset,
			.fullName = source.fullName,
		};

		functionEntry.key = functionEntry.owner + "::" + functionEntry.name;

		for (const auto flag : std::views::split(source.functionFlags, '|'))
		{
			if (!flag.empty())
				functionEntry.flags.emplace_back(flag.begin(), flag.end());
		}

		for (const auto& parameter : source.parameters)
		{
			functionEntry.params.push_back({
			    .type = parameter.type.ToCpp(false),
			    .name = parameter.name,
			    .out = (parameter.propertyFlags & outParameterFlag) != 0,
			});
		}

		return functionEntry;
	}

	std::string ScriptPath(const Reflection::Package& source)
	{
		for (const auto* structure : source.combinedStructsAndClasses)
		{
			const auto separator = structure->fullName.rfind('.');

			if (separator != std::string::npos)
				return structure->fullName.substr(0, separator);
		}

		for (const auto& enumeration : source.enums)
		{
			const auto separator = enumeration.fullName.rfind('.');

			if (separator != std::string::npos)
				return enumeration.fullName.substr(0, separator);
		}

		return "/Script/" + source.packageName;
	}

	void IndexPackages()
	{
		for (const auto& packageEntry : packages)
		{
			packagesByName[packageEntry.name] = &packageEntry;

			for (const auto* structList : { &packageEntry.classes, &packageEntry.structs })
			{
				for (const auto& structEntry : *structList)
				{
					structsByName[structEntry.name] = &structEntry;
					packagesByObject[structEntry.name] = &packageEntry;
				}
			}

			for (const auto& enumEntry : packageEntry.enums)
			{
				enumsByName[enumEntry.name] = &enumEntry;
				packagesByObject[enumEntry.name] = &packageEntry;
			}

			for (const auto& functionEntry : packageEntry.functions)
			{
				functionsByKey[functionEntry.key] = &functionEntry;
				packagesByObject[functionEntry.key] = &packageEntry;
			}
		}
	}

	bool IsIdentifierStart(const char character)
	{
		return std::isalpha(static_cast<unsigned char>(character)) || character == '_';
	}

	bool IsIdentifierCharacter(const char character)
	{
		return std::isalnum(static_cast<unsigned char>(character)) || character == '_';
	}

	bool StartsWithEngineTypePrefix(const std::string& word, const std::string_view prefixes)
	{
		return word.size() > 1 && prefixes.find(word[0]) != std::string_view::npos &&
		       std::isupper(static_cast<unsigned char>(word[1]));
	}

	std::vector<std::string> IdentifierWords(const std::string& type)
	{
		std::vector<std::string> words;
		size_t position = 0;

		while (position < type.size())
		{
			if (!IsIdentifierStart(type[position]))
			{
				position++;
				continue;
			}

			const size_t start = position;

			while (position < type.size() && IsIdentifierCharacter(type[position]))
				position++;

			words.push_back(type.substr(start, position - start));
		}

		return words;
	}
}

void Workspace::Populate(const Reflection::Database& database)
{
	Clear();

	packages.reserve(database.Packages().size());

	for (const auto& source : database.Packages())
	{
		Package packageEntry{ .name = source.packageName, .scriptPath = ScriptPath(source) };

		int index = 0;

		for (const auto& classSource : source.classes)
			packageEntry.classes.push_back(ConvertStruct(classSource, index++));

		for (const auto& structSource : source.structs)
			packageEntry.structs.push_back(ConvertStruct(structSource, index++));

		for (const auto& enumSource : source.enums)
			packageEntry.enums.push_back(ConvertEnum(enumSource, index++));

		for (const auto* functionSource : source.functions)
			packageEntry.functions.push_back(ConvertFunction(*functionSource, index++));

		packages.push_back(std::move(packageEntry));
	}

	IndexPackages();
}

void Workspace::Clear()
{
	structsByName.clear();
	enumsByName.clear();
	functionsByKey.clear();
	packagesByObject.clear();
	packagesByName.clear();
	packages.clear();
}

void Workspace::SetProject(Project newProject)
{
	project = std::move(newProject);
}

void Workspace::SetOffsets(std::vector<Offset> newOffsets)
{
	offsets = std::move(newOffsets);
}

const Workspace::Project& Workspace::GetProject()
{
	return project;
}

const std::vector<Workspace::Package>& Workspace::Packages()
{
	return packages;
}

const std::vector<Workspace::Offset>& Workspace::Offsets()
{
	return offsets;
}

const Workspace::LiveSettings& Workspace::Live()
{
	return liveSettings;
}

const Workspace::Package* Workspace::FindPackage(const std::string_view name)
{
	const auto found = packagesByName.find(name);

	return found == packagesByName.end() ? nullptr : found->second;
}

const Workspace::Struct* Workspace::FindStruct(const std::string_view name)
{
	const auto found = structsByName.find(name);

	return found == structsByName.end() ? nullptr : found->second;
}

const Workspace::Enum* Workspace::FindEnum(const std::string_view name)
{
	const auto found = enumsByName.find(name);

	return found == enumsByName.end() ? nullptr : found->second;
}

const Workspace::Function* Workspace::FindFunction(const std::string_view key)
{
	const auto found = functionsByKey.find(key);

	return found == functionsByKey.end() ? nullptr : found->second;
}

const Workspace::Package* Workspace::PackageOf(const std::string_view objectName)
{
	const auto found = packagesByObject.find(objectName);

	return found == packagesByObject.end() ? nullptr : found->second;
}

bool Workspace::HasObject(const std::string_view name)
{
	return structsByName.contains(name) || enumsByName.contains(name);
}

size_t Workspace::ObjectCount()
{
	return structsByName.size() + enumsByName.size() + functionsByKey.size();
}

std::vector<const Workspace::Struct*> Workspace::SuperChain(const Struct& structEntry)
{
	constexpr size_t maximumChainLength = 32;

	std::vector<const Struct*> chain{ &structEntry };
	const Struct* current = &structEntry;

	while (!current->superName.empty() && chain.size() < maximumChainLength)
	{
		current = FindStruct(current->superName);
		if (!current)
			break;

		chain.insert(chain.begin(), current);
	}

	return chain;
}

uint32_t Workspace::InheritedSize(const Struct& structEntry)
{
	const auto* superStruct = structEntry.superName.empty() ? nullptr : FindStruct(structEntry.superName);

	return superStruct ? superStruct->size : 0;
}

std::optional<std::string> Workspace::TemplateArgument(const std::string& type)
{
	const size_t open = type.find('<');

	if (open == std::string::npos || type.empty() || type.back() != '>')
		return std::nullopt;

	for (size_t index = 0; index < open; index++)
	{
		if (!std::isalpha(static_cast<unsigned char>(type[index])))
			return std::nullopt;
	}

	auto argument = type.substr(open + 1, type.size() - open - 2);

	const auto first = argument.find_first_not_of(' ');
	const auto last = argument.find_last_not_of(' ');

	return first == std::string::npos ? std::string() : argument.substr(first, last - first + 1);
}

std::string Workspace::MemberKind(const Member& member)
{
	if (member.missed) return "missing";

	if (member.bit >= 0) return "bitfield";

	if (member.type.ends_with('*')) return "pointer";

	if (member.type.starts_with("TArray<") || member.type.starts_with("TSet<") || member.type.starts_with("TMap<"))
		return "container";

	if (member.type.starts_with("TEnumAsByte<") || FindEnum(member.type)) return "enum";

	if (member.type.starts_with("TWeakObjectPtr<") || member.type.starts_with("TSubclassOf<") ||
	    member.type.starts_with("TSoftObjectPtr<"))
		return "pointer";

	if (StartsWithEngineTypePrefix(member.type, "F") && !builtinTypes.contains(member.type)) return "struct";

	return "value";
}

std::vector<Workspace::TypeToken> Workspace::TypeTokens(const std::string& type)
{
	std::vector<TypeToken> tokens;
	size_t position = 0;

	while (position < type.size())
	{
		const size_t start = position;

		if (!IsIdentifierStart(type[position]))
		{
			while (position < type.size() && !IsIdentifierStart(type[position]))
				position++;

			tokens.push_back({ type.substr(start, position - start), "faint" });
			continue;
		}

		while (position < type.size() && IsIdentifierCharacter(type[position]))
			position++;

		auto word = type.substr(start, position - start);

		if (HasObject(word))
			tokens.push_back({ std::move(word), "link" });
		else if (primitiveWords.contains(word))
			tokens.push_back({ std::move(word), "kw" });
		else
			tokens.push_back({ std::move(word), "plain" });
	}

	return tokens;
}

std::vector<std::string> Workspace::UndefinedTypes()
{
	std::set<std::string> names;

	for (const auto& [name, structEntry] : structsByName)
	{
		for (const auto& member : structEntry->members)
		{
			for (auto& word : IdentifierWords(member.type))
			{
				if (primitiveWords.contains(word) || templateWords.contains(word) || builtinTypes.contains(word))
					continue;

				if (!StartsWithEngineTypePrefix(word, "AUFE") || HasObject(word))
					continue;

				names.insert(std::move(word));
			}
		}
	}

	return { names.begin(), names.end() };
}

uint32_t Workspace::HashString(const std::string_view text)
{
	uint32_t hash = 2166136261u;

	for (const char character : text)
	{
		hash ^= static_cast<unsigned char>(character);
		hash *= 16777619u;
	}

	return hash;
}

uint64_t Workspace::FakeAddress(const std::string_view seed)
{
	return 0x1f4c0000000ull + static_cast<uint64_t>(HashString(seed) % 0x3ffffffu) * 0x10;
}

std::string Workspace::Hex(const uint64_t value, const int width)
{
	return std::format("0x{:0{}X}", value, width);
}

std::string Workspace::ShortHex(const uint64_t value)
{
	return std::format("0x{:X}", value);
}

std::string Workspace::FormatCount(const int64_t value)
{
	auto digits = std::to_string(value < 0 ? -value : value);

	for (int position = static_cast<int>(digits.size()) - 3; position > 0; position -= 3)
		digits.insert(static_cast<size_t>(position), ",");

	return value < 0 ? "-" + digits : digits;
}

std::string Workspace::StripPrefix(const std::string& name)
{
	if (name.find('_') != std::string::npos)
		return name;

	return StartsWithEngineTypePrefix(name, "AUF") ? name.substr(1) : name;
}
