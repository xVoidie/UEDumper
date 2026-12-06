#pragma once

#include "Core/Base/Logger.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace SampleData
{
	struct Member
	{
		uint32_t offset = 0;
		int bit = -1;
		std::string type;
		std::string name;
		uint32_t size = 0;
		bool missed = false;
		bool edited = false;
	};

	struct Struct
	{
		bool isClass = false;
		std::string name;
		std::string superName;
		uint32_t size = 0;
		int index = 0;
		uint64_t address = 0;
		std::string fullName;
		std::vector<Member> members;
	};

	struct EnumItem
	{
		std::string name;
		int64_t value = 0;
	};

	struct Enum
	{
		std::string name;
		std::string type;
		int index = 0;
		uint64_t address = 0;
		std::string fullName;
		std::vector<EnumItem> items;
	};

	struct Parameter
	{
		std::string type;
		std::string name;
		bool out = false;
	};

	struct Function
	{
		std::string key;
		std::string owner;
		std::string name;
		std::string returnType;
		std::vector<std::string> flags;
		std::vector<Parameter> params;
		int index = 0;
		uint64_t address = 0;
		uint64_t binaryOffset = 0;
		std::string fullName;
	};

	struct Package
	{
		std::string name;
		std::string scriptPath;
		std::vector<Struct> classes;
		std::vector<Struct> structs;
		std::vector<Enum> enums;
		std::vector<Function> functions;

		[[nodiscard]] size_t itemCount() const { return classes.size() + structs.size() + enums.size() + functions.size(); }
	};

	struct Offset
	{
		std::string name;
		uint64_t value = 0;
		std::vector<std::string> flags;
	};

	struct LogSeed
	{
		LogLevel level = LogLevel::Info;
		std::string origin;
		std::string message;
	};

	struct DumpStage
	{
		std::string label;
		int total = 0;
	};

	struct Project
	{
		std::string dumperVersion;
		std::string engineVersion;
		std::string projectName;
		std::string processName;
		uint32_t processId = 0;
		std::string baseAddress;
		std::string workingDirectory;
	};

	struct LiveSettings
	{
		std::unordered_map<std::string, double> floats;
		std::unordered_map<std::string, int64_t> integers;
		std::unordered_map<std::string, int> arrayCounts;
		std::unordered_set<std::string> nullPointers;
		std::unordered_map<std::string, std::string> realClasses;
		std::vector<std::string> actorPool;
		std::unordered_map<std::string, std::string> nameValues;
	};

	struct TypeToken
	{
		std::string text;
		std::string style;
	};

	bool load(const std::filesystem::path& path);

	const Project& project();

	const std::vector<Package>& packages();

	const std::vector<Offset>& offsets();

	const std::vector<LogSeed>& log();

	const std::vector<LogSeed>& readmeErrors();

	const std::vector<DumpStage>& dumpStages();

	const LiveSettings& live();

	const Package* findPackage(std::string_view name);

	const Struct* findStruct(std::string_view name);

	const Enum* findEnum(std::string_view name);

	const Function* findFunction(std::string_view key);

	const Package* packageOf(std::string_view objectName);

	bool hasObject(std::string_view name);

	size_t objectCount();

	std::vector<const Struct*> superChain(const Struct& structEntry);

	uint32_t inheritedSize(const Struct& structEntry);

	std::optional<std::string> templateArgument(const std::string& type);

	std::string memberKind(const Member& member);

	std::vector<TypeToken> typeTokens(const std::string& type);

	std::vector<std::string> undefinedTypes();

	uint32_t hashString(std::string_view text);

	uint64_t fakeAddress(std::string_view seed);

	std::string hex(uint64_t value, int width = 4);

	std::string shortHex(uint64_t value);

	std::string formatCount(int64_t value);

	std::string stripPrefix(const std::string& name);
}
