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

		[[nodiscard]] size_t ItemCount() const { return classes.size() + structs.size() + enums.size() + functions.size(); }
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

	bool Load(const std::filesystem::path& path);

	const Project& GetProject();

	const std::vector<Package>& Packages();

	const std::vector<Offset>& Offsets();

	const std::vector<LogSeed>& Log();

	const std::vector<LogSeed>& ReadmeErrors();

	const std::vector<DumpStage>& DumpStages();

	const LiveSettings& Live();

	const Package* FindPackage(std::string_view name);

	const Struct* FindStruct(std::string_view name);

	const Enum* FindEnum(std::string_view name);

	const Function* FindFunction(std::string_view key);

	const Package* PackageOf(std::string_view objectName);

	bool HasObject(std::string_view name);

	size_t ObjectCount();

	std::vector<const Struct*> SuperChain(const Struct& structEntry);

	uint32_t InheritedSize(const Struct& structEntry);

	std::optional<std::string> TemplateArgument(const std::string& type);

	std::string MemberKind(const Member& member);

	std::vector<TypeToken> TypeTokens(const std::string& type);

	std::vector<std::string> UndefinedTypes();

	uint32_t HashString(std::string_view text);

	uint64_t FakeAddress(std::string_view seed);

	std::string Hex(uint64_t value, int width = 4);

	std::string ShortHex(uint64_t value);

	std::string FormatCount(int64_t value);

	std::string StripPrefix(const std::string& name);
}
