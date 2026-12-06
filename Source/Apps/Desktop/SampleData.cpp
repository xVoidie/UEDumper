#include "Apps/Desktop/SampleData.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cctype>
#include <format>
#include <fstream>
#include <set>

namespace
{
	SampleData::Project sampleProject;
	std::vector<SampleData::Package> samplePackages;
	std::vector<SampleData::Offset> sampleOffsets;
	std::vector<SampleData::LogSeed> sampleLog;
	std::vector<SampleData::LogSeed> sampleReadmeErrors;
	std::vector<SampleData::DumpStage> sampleDumpStages;
	SampleData::LiveSettings sampleLive;

	std::unordered_set<std::string> primitiveWords;
	std::unordered_set<std::string> templateWords;
	std::unordered_set<std::string> builtinTypes;

	std::unordered_map<std::string_view, const SampleData::Struct*> structsByName;
	std::unordered_map<std::string_view, const SampleData::Enum*> enumsByName;
	std::unordered_map<std::string_view, const SampleData::Function*> functionsByKey;
	std::unordered_map<std::string_view, const SampleData::Package*> packagesByObject;
	std::unordered_map<std::string_view, const SampleData::Package*> packagesByName;

	LogLevel parseLevel(const std::string& level)
	{
		if (level == "debug") return LogLevel::Debug;

		if (level == "warning") return LogLevel::Warning;

		if (level == "error") return LogLevel::Error;

		return LogLevel::Info;
	}

	std::vector<SampleData::LogSeed> parseLog(const nlohmann::json& entries)
	{
		std::vector<SampleData::LogSeed> seeds;

		for (const auto& entry : entries)
			seeds.push_back({ parseLevel(entry[0]), entry[1], entry[2] });

		return seeds;
	}

	SampleData::Struct parseStruct(const nlohmann::json& source, const bool isClass)
	{
		SampleData::Struct structEntry{
			.isClass = isClass,
			.name = source["name"],
			.superName = source["super"],
			.size = source["size"],
			.index = source["index"],
			.address = source["address"],
			.fullName = source["fullName"],
		};

		for (const auto& member : source["members"])
		{
			const int flag = member[5];

			structEntry.members.push_back({
			    .offset = member[0],
			    .bit = member[1],
			    .type = member[2],
			    .name = member[3],
			    .size = member[4],
			    .missed = flag == 1,
			    .edited = flag == 2,
			});
		}

		return structEntry;
	}

	SampleData::Enum parseEnum(const nlohmann::json& source)
	{
		SampleData::Enum enumEntry{
			.name = source["name"],
			.type = source["type"],
			.index = source["index"],
			.address = source["address"],
			.fullName = source["fullName"],
		};

		for (const auto& item : source["items"])
			enumEntry.items.push_back({ item[0], item[1] });

		return enumEntry;
	}

	SampleData::Function parseFunction(const nlohmann::json& source)
	{
		SampleData::Function functionEntry{
			.owner = source["owner"],
			.name = source["name"],
			.returnType = source["returnType"],
			.flags = source["flags"],
			.index = source["index"],
			.address = source["address"],
			.binaryOffset = source["binaryOffset"],
			.fullName = source["fullName"],
		};

		functionEntry.key = functionEntry.owner + "::" + functionEntry.name;

		for (const auto& param : source["params"])
			functionEntry.params.push_back({ param[0], param[1], param[2] == 1 });

		return functionEntry;
	}

	void parseLive(const nlohmann::json& source)
	{
		for (const auto& [name, value] : source["floats"].items())
			sampleLive.floats[name] = value;

		for (const auto& [name, value] : source["integers"].items())
			sampleLive.integers[name] = value;

		for (const auto& [name, value] : source["arrayCounts"].items())
			sampleLive.arrayCounts[name] = value;

		for (const auto& name : source["nullPointers"])
			sampleLive.nullPointers.insert(name);

		for (const auto& [name, value] : source["realClasses"].items())
			sampleLive.realClasses[name] = value;

		for (const auto& name : source["actorPool"])
			sampleLive.actorPool.push_back(name);

		for (const auto& [name, value] : source["nameValues"].items())
			sampleLive.nameValues[name] = value;
	}

	void indexPackages()
	{
		for (const auto& packageEntry : samplePackages)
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

	bool isIdentifierStart(const char character)
	{
		return std::isalpha(static_cast<unsigned char>(character)) || character == '_';
	}

	bool isIdentifierCharacter(const char character)
	{
		return std::isalnum(static_cast<unsigned char>(character)) || character == '_';
	}

	bool startsWithEngineTypePrefix(const std::string& word, const std::string_view prefixes)
	{
		return word.size() > 1 && prefixes.find(word[0]) != std::string_view::npos &&
		       std::isupper(static_cast<unsigned char>(word[1]));
	}

	std::vector<std::string> identifierWords(const std::string& type)
	{
		std::vector<std::string> words;
		size_t position = 0;

		while (position < type.size())
		{
			if (!isIdentifierStart(type[position]))
			{
				position++;
				continue;
			}

			const size_t start = position;

			while (position < type.size() && isIdentifierCharacter(type[position]))
				position++;

			words.push_back(type.substr(start, position - start));
		}

		return words;
	}
}

bool SampleData::load(const std::filesystem::path& path)
{
	std::ifstream file(path);
	if (!file)
		return false;

	const auto document = nlohmann::json::parse(file, nullptr, false);
	if (document.is_discarded())
		return false;

	const auto& projectSource = document["project"];

	sampleProject = {
		.dumperVersion = projectSource["dumperVersion"],
		.engineVersion = projectSource["engineVersion"],
		.projectName = projectSource["projectName"],
		.processName = projectSource["processName"],
		.processId = projectSource["processId"],
		.baseAddress = projectSource["baseAddress"],
		.workingDirectory = projectSource["workingDirectory"],
	};

	for (const auto& offset : document["offsets"])
		sampleOffsets.push_back({ offset["name"], offset["value"], offset["flags"] });

	sampleLog = parseLog(document["log"]);
	sampleReadmeErrors = parseLog(document["readmeErrors"]);

	for (const auto& stage : document["dumpStages"])
		sampleDumpStages.push_back({ stage["label"], stage["total"] });

	for (const auto& word : document["types"]["primitive"])
		primitiveWords.insert(word);

	for (const auto& word : document["types"]["template"])
		templateWords.insert(word);

	for (const auto& word : document["types"]["builtin"])
		builtinTypes.insert(word);

	parseLive(document["live"]);

	for (const auto& packageSource : document["packages"])
	{
		Package packageEntry{ .name = packageSource["name"], .scriptPath = packageSource["scriptPath"] };

		for (const auto& classSource : packageSource["classes"])
			packageEntry.classes.push_back(parseStruct(classSource, true));

		for (const auto& structSource : packageSource["structs"])
			packageEntry.structs.push_back(parseStruct(structSource, false));

		for (const auto& enumSource : packageSource["enums"])
			packageEntry.enums.push_back(parseEnum(enumSource));

		for (const auto& functionSource : packageSource["functions"])
			packageEntry.functions.push_back(parseFunction(functionSource));

		samplePackages.push_back(std::move(packageEntry));
	}

	indexPackages();
	return true;
}

const SampleData::Project& SampleData::project()
{
	return sampleProject;
}

const std::vector<SampleData::Package>& SampleData::packages()
{
	return samplePackages;
}

const std::vector<SampleData::Offset>& SampleData::offsets()
{
	return sampleOffsets;
}

const std::vector<SampleData::LogSeed>& SampleData::log()
{
	return sampleLog;
}

const std::vector<SampleData::LogSeed>& SampleData::readmeErrors()
{
	return sampleReadmeErrors;
}

const std::vector<SampleData::DumpStage>& SampleData::dumpStages()
{
	return sampleDumpStages;
}

const SampleData::LiveSettings& SampleData::live()
{
	return sampleLive;
}

const SampleData::Package* SampleData::findPackage(const std::string_view name)
{
	const auto found = packagesByName.find(name);

	return found == packagesByName.end() ? nullptr : found->second;
}

const SampleData::Struct* SampleData::findStruct(const std::string_view name)
{
	const auto found = structsByName.find(name);

	return found == structsByName.end() ? nullptr : found->second;
}

const SampleData::Enum* SampleData::findEnum(const std::string_view name)
{
	const auto found = enumsByName.find(name);

	return found == enumsByName.end() ? nullptr : found->second;
}

const SampleData::Function* SampleData::findFunction(const std::string_view key)
{
	const auto found = functionsByKey.find(key);

	return found == functionsByKey.end() ? nullptr : found->second;
}

const SampleData::Package* SampleData::packageOf(const std::string_view objectName)
{
	const auto found = packagesByObject.find(objectName);

	return found == packagesByObject.end() ? nullptr : found->second;
}

bool SampleData::hasObject(const std::string_view name)
{
	return structsByName.contains(name) || enumsByName.contains(name);
}

size_t SampleData::objectCount()
{
	return structsByName.size() + enumsByName.size() + functionsByKey.size();
}

std::vector<const SampleData::Struct*> SampleData::superChain(const Struct& structEntry)
{
	constexpr size_t maximumChainLength = 32;

	std::vector<const Struct*> chain{ &structEntry };
	const Struct* current = &structEntry;

	while (!current->superName.empty() && chain.size() < maximumChainLength)
	{
		current = findStruct(current->superName);
		if (!current)
			break;

		chain.insert(chain.begin(), current);
	}

	return chain;
}

uint32_t SampleData::inheritedSize(const Struct& structEntry)
{
	const auto* superStruct = structEntry.superName.empty() ? nullptr : findStruct(structEntry.superName);

	return superStruct ? superStruct->size : 0;
}

std::optional<std::string> SampleData::templateArgument(const std::string& type)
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

std::string SampleData::memberKind(const Member& member)
{
	if (member.missed) return "missing";

	if (member.bit >= 0) return "bitfield";

	if (member.type.ends_with('*')) return "pointer";

	if (member.type.starts_with("TArray<") || member.type.starts_with("TSet<") || member.type.starts_with("TMap<"))
		return "container";

	if (member.type.starts_with("TEnumAsByte<") || findEnum(member.type)) return "enum";

	if (member.type.starts_with("TWeakObjectPtr<") || member.type.starts_with("TSubclassOf<") ||
	    member.type.starts_with("TSoftObjectPtr<"))
		return "pointer";

	if (startsWithEngineTypePrefix(member.type, "F") && !builtinTypes.contains(member.type)) return "struct";

	return "value";
}

std::vector<SampleData::TypeToken> SampleData::typeTokens(const std::string& type)
{
	std::vector<TypeToken> tokens;
	size_t position = 0;

	while (position < type.size())
	{
		const size_t start = position;

		if (!isIdentifierStart(type[position]))
		{
			while (position < type.size() && !isIdentifierStart(type[position]))
				position++;

			tokens.push_back({ type.substr(start, position - start), "faint" });
			continue;
		}

		while (position < type.size() && isIdentifierCharacter(type[position]))
			position++;

		auto word = type.substr(start, position - start);

		if (hasObject(word))
			tokens.push_back({ std::move(word), "link" });
		else if (primitiveWords.contains(word))
			tokens.push_back({ std::move(word), "kw" });
		else
			tokens.push_back({ std::move(word), "plain" });
	}

	return tokens;
}

std::vector<std::string> SampleData::undefinedTypes()
{
	std::set<std::string> names;

	for (const auto& [name, structEntry] : structsByName)
	{
		for (const auto& member : structEntry->members)
		{
			for (auto& word : identifierWords(member.type))
			{
				if (primitiveWords.contains(word) || templateWords.contains(word) || builtinTypes.contains(word))
					continue;

				if (!startsWithEngineTypePrefix(word, "AUFE") || hasObject(word))
					continue;

				names.insert(std::move(word));
			}
		}
	}

	return { names.begin(), names.end() };
}

uint32_t SampleData::hashString(const std::string_view text)
{
	uint32_t hash = 2166136261u;

	for (const char character : text)
	{
		hash ^= static_cast<unsigned char>(character);
		hash *= 16777619u;
	}

	return hash;
}

uint64_t SampleData::fakeAddress(const std::string_view seed)
{
	return 0x1f4c0000000ull + static_cast<uint64_t>(hashString(seed) % 0x3ffffffu) * 0x10;
}

std::string SampleData::hex(const uint64_t value, const int width)
{
	return std::format("0x{:0{}X}", value, width);
}

std::string SampleData::shortHex(const uint64_t value)
{
	return std::format("0x{:X}", value);
}

std::string SampleData::formatCount(const int64_t value)
{
	auto digits = std::to_string(value < 0 ? -value : value);

	for (int position = static_cast<int>(digits.size()) - 3; position > 0; position -= 3)
		digits.insert(static_cast<size_t>(position), ",");

	return value < 0 ? "-" + digits : digits;
}

std::string SampleData::stripPrefix(const std::string& name)
{
	if (name.find('_') != std::string::npos)
		return name;

	return startsWithEngineTypePrefix(name, "AUF") ? name.substr(1) : name;
}
