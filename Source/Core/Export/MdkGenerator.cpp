#include "Core/Export/MdkGenerator.hpp"

#include "Core/Base/Logger.hpp"
#include "Core/Engine/Decryption.hpp"
#include "Core/Export/BasicType.hpp"
#include "Core/Export/Identifier.hpp"
#include "Core/Export/MdkTemplate.hpp"
#include "Core/Export/PackageSorter.hpp"
#include "Core/Layout/MemberOffsets.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <fstream>
#include <ranges>
#include <set>
#include <string>
#include <system_error>
#include <unordered_map>
#include <vector>

namespace MdkGenerator
{
	namespace
	{
		constexpr uint64_t OutParmFlag = 0x0000000000000100;

		constexpr const char* MasterHeaderPreamble = R"(
/********************************************************
*                                                       *
*     MDK generated using UEDumper by Spuckwaffel.		*
*                                                       *
********************************************************/

/// Include this file into your project and link the mdk library from Library/.
/// Structs that couldn't be defined automatically are in Packages/BasicType.h.

#pragma once

#include "MDK/MDK.hpp"
#include "MDK/Containers.hpp"

)";

		constexpr std::string_view LibraryTypes[] = { "TArray", "FString", "TPair", "TSet", "TSetElement", "TMap" };

		constexpr std::string_view RuntimeMembers[] = { "UObject.ClassPrivate", "UObject.OuterPrivate", "UObject.NamePrivate", "UStruct.SuperStruct" };

		constexpr std::string_view NameMembers[] = { "UObject.NamePrivate", "FField.NamePrivate", "FFieldClass.Name" };

		constexpr const char* DecryptionHelpers = R"(
	constexpr int64_t Signed(const uint64_t value)
	{
		return static_cast<int64_t>(value);
	}

	template <typename T>
	constexpr uint64_t RotateLeft(const uint64_t value, const uint64_t count)
	{
		return std::rotl(static_cast<T>(value), static_cast<int>(count % (sizeof(T) * 8)));
	}

	template <typename T>
	constexpr uint64_t RotateRight(const uint64_t value, const uint64_t count)
	{
		return std::rotr(static_cast<T>(value), static_cast<int>(count % (sizeof(T) * 8)));
	}

	template <typename T>
	constexpr uint64_t ByteSwap(const uint64_t value)
	{
		return std::byteswap(static_cast<T>(value));
	}

	constexpr uint64_t CarrylessMultiply(const uint64_t left, const uint64_t right)
	{
		uint64_t product = 0;

		for (int bit = 0; bit < 64; bit++)
		{
			if ((right >> bit) & 1)
				product ^= left << bit;
		}

		return product;
	}

	constexpr uint64_t CarrylessMultiplyHigh(const uint64_t left, const uint64_t right)
	{
		uint64_t product = 0;

		for (int bit = 1; bit < 64; bit++)
		{
			if ((right >> bit) & 1)
				product ^= left >> (64 - bit);
		}

		return product;
	}

	constexpr uint64_t ShiftLeft(const uint64_t value, const uint64_t count)
	{
		const int64_t signedCount = Signed(count);

		if (signedCount <= -64 || signedCount >= 64)
			return 0;

		return signedCount >= 0 ? value << signedCount : value >> -signedCount;
	}

	constexpr uint64_t ShiftRight(const uint64_t value, const uint64_t count)
	{
		return ShiftLeft(value, 0 - count);
	}

	constexpr uint64_t FloorDivide(const uint64_t left, const uint64_t right)
	{
		const int64_t dividend = Signed(left);
		const int64_t divisor = Signed(right);

		if (divisor == 0)
			return 0;

		if (divisor == -1)
			return 0 - left;

		int64_t quotient = dividend / divisor;

		if (dividend % divisor != 0 && (dividend < 0) != (divisor < 0))
			quotient--;

		return static_cast<uint64_t>(quotient);
	}

	constexpr uint64_t FloorModulo(const uint64_t left, const uint64_t right)
	{
		const int64_t dividend = Signed(left);
		const int64_t divisor = Signed(right);

		if (divisor == 0 || divisor == -1)
			return 0;

		int64_t remainder = dividend % divisor;

		if (remainder != 0 && (remainder < 0) != (divisor < 0))
			remainder += divisor;

		return static_cast<uint64_t>(remainder);
	}

	constexpr uint64_t MinimumInteger(const uint64_t left, const uint64_t right)
	{
		return Signed(left) < Signed(right) ? left : right;
	}

	constexpr uint64_t MaximumInteger(const uint64_t left, const uint64_t right)
	{
		return Signed(left) > Signed(right) ? left : right;
	}

	template <typename T>
	uint64_t ReadSigned(const uint64_t address)
	{
		return static_cast<uint64_t>(static_cast<int64_t>(Memory::Read<T>(address)));
	}

	class Table
	{
	public:
		Table() = default;

		Table(const std::initializer_list<uint64_t> values)
		{
			uint64_t key = 1;

			for (const auto value : values)
				entries[key++] = value;
		}

		[[nodiscard]] uint64_t Get(const uint64_t key) const
		{
			const auto found = entries.find(key);

			return found == entries.end() ? 0 : found->second;
		}

		[[nodiscard]] bool Has(const uint64_t key) const { return entries.contains(key); }

		void Set(const uint64_t key, const uint64_t value) { entries[key] = value; }

		void Erase(const uint64_t key) { entries.erase(key); }

	private:
		std::unordered_map<uint64_t, uint64_t> entries;
	};
)";

		struct MemberDecryption
		{
			std::set<std::string> hookedMembers;
			bool hasNameHooks = false;
		};

		std::string ApiName(const std::string_view hookName)
		{
			std::string name(hookName);
			std::erase(name, '.');

			return name;
		}

		MemberDecryption CollectMemberDecryption(const DecryptionCode& decryption)
		{
			MemberDecryption memberDecryption;

			for (const auto& hook : decryption.hooks)
			{
				if (hook.starts_with("FName."))
				{
					memberDecryption.hasNameHooks = memberDecryption.hasNameHooks || hook != "FName.Header" && hook != "FName.Character";
					continue;
				}

				if (!std::ranges::contains(Decryption::pointNames, hook))
					memberDecryption.hookedMembers.insert(hook);
			}

			return memberDecryption;
		}

		std::string MemberDecryptFunction(const MemberDecryption& memberDecryption, const std::string& structName, const Reflection::Member& member)
		{
			const auto path = structName + "." + member.name;

			if (memberDecryption.hookedMembers.contains(path))
				return "&MDKDecryption::" + ApiName(path);

			if (memberDecryption.hasNameHooks && member.type.name == "FName")
				return "&MDKDecryption::FNameRecord";

			return {};
		}

		void WriteCredits(std::ostream& stream)
		{
			stream << R"(
/********************************************************
*                                                       *
*   Package generated using UEDumper by Spuckwaffel.    *
*                                                       *
********************************************************/

)";
		}

		bool PrepareDirectory(const std::filesystem::path& directory)
		{
			std::error_code errorCode;
			std::filesystem::remove_all(directory, errorCode);
			std::filesystem::create_directories(directory, errorCode);

			if (errorCode)
			{
				Logger::Log(LogLevel::Error, "MDK GEN", "Failed to create directory %s: %s", directory.string().c_str(), errorCode.message().c_str());
				return false;
			}

			return true;
		}

		bool IsStructType(const Reflection::FieldType& type)
		{
			return !type.name.empty() && type.name[0] == 'F';
		}

		void WriteMembers(std::ostream& stream, const Reflection::Struct& structure, const MemberDecryption& memberDecryption)
		{
			const std::string structName = Identifier::Sanitize(structure.cppName);

			std::unordered_map<std::string, int> definedMembers;

			for (const auto& member : structure.definedMembers)
			{
				if (member.missed)
					continue;

				std::string memberName = Identifier::Sanitize(member.name, true);
				if (member.name.empty())
					memberName = "noname";

				const std::string typeName = member.type.ToCpp();
				std::string macroType;

				if (IsStructType(member.type))
					macroType = "SMember(" + typeName + ")";
				else if (!member.type.clickable)
					macroType = "DMember(" + typeName + ")";
				else
					macroType = "CMember(" + typeName + ")";

				if (const auto it = definedMembers.find(memberName); it != definedMembers.end())
				{
					const int duplicateIndex = it->second++;
					memberName += std::to_string(duplicateIndex);
				}
				else
					definedMembers.emplace(memberName, 1);

				if (!memberName.empty() && std::isdigit(static_cast<unsigned char>(memberName[0])))
					memberName.insert(0, 1, '_');

				const std::string declaration = std::format("{:<50} {}", macroType, memberName);
				const int isBit = member.isBit ? 1 : 0;

				const auto decryptFunction = MemberDecryptFunction(memberDecryption, structName, member);
				const auto memberInfo = decryptFunction.empty() ? std::format("{{0x{:X}, {}, {}, {}}}", member.offset, member.size, isBit, member.bitOffset) : std::format("{{0x{:X}, {}, {}, {}, {}}}", member.offset, member.size, isBit, member.bitOffset, decryptFunction);

				if (IsStructType(member.type))
					stream << std::format("\t{:<110} OFFSET(GetStruct<T>, {})", declaration, memberInfo);
				else if (!member.type.clickable)
					stream << std::format("\t{:<110} OFFSET(Get<{}>, {})", declaration, typeName, memberInfo);
				else
					stream << std::format("\t{:<110} OFFSET(Get<T>, {})", declaration, memberInfo);

				stream << std::endl;
			}
		}

		void WriteFunctions(std::ostream& stream, const Reflection::Struct& structure)
		{
			if (!structure.functions.empty())
				stream << "\n\n\t/// Functions" << std::endl;

			for (const auto& function : structure.functions)
			{
				stream << "\t// Function " << function.fullName << std::endl;

				std::string signature = function.returnType.ToCpp() + " " + function.cppName + "(";

				for (const auto& parameter : function.parameters)
				{
					signature += parameter.type.ToCpp();

					if (parameter.arrayDim > 1)
						signature += "*";
					else if (parameter.propertyFlags & OutParmFlag)
						signature += "&";

					signature += " " + parameter.name + ", ";
				}

				if (!function.parameters.empty())
					signature.erase(signature.size() - 2);

				signature += ");";

				stream << std::format("\t// {:<120} // [0x{:x}] {:<20} ", signature, function.binaryOffset, function.functionFlags) << std::endl;
			}
		}

		void WriteStructs(std::ostream& stream, const std::vector<Reflection::Struct*>& structures, std::vector<std::string>& allNames, const MemberDecryption& memberDecryption)
		{
			for (const auto* structure : structures)
			{
				const std::string structName = Identifier::Sanitize(structure->cppName);

				if (std::ranges::find(allNames, structName) != allNames.end())
					continue;
				allNames.push_back(structName);

				stream << (structure->isClass ? "/// Class " : "/// Struct ") << structure->fullName << std::endl;
				stream << "/// " << std::format("Size: 0x{:04X} (0x{:06X} - 0x{:06X})", structure->size - structure->InheritedSize(), structure->InheritedSize(), structure->size) << std::endl;

				stream << "class " << structName;

				if (structure->inherited)
					stream << " : public " << Identifier::Sanitize(structure->supers[0]->cppName);
				else
					stream << " : public MDKBase";

				stream << "\n{ " << std::endl;

				stream << "\tfriend MDKHandler;\n";
				stream << "\tfriend MDKBase;\n";
				stream << "\tstatic inline constexpr uint64_t MDKClassSize = " << structure->size << ";\n\n";

				stream << "public:" << std::endl;

				WriteMembers(stream, *structure, memberDecryption);
				WriteFunctions(stream, *structure);

				stream << "};\n\n";
			}
		}

		void WriteEnums(std::ostream& stream, const std::vector<Reflection::Enum>& enums)
		{
			for (const auto& enumeration : enums)
			{
				stream << "/// Enum " << enumeration.fullName << std::endl;
				stream << "/// " << std::format("Size: 0x{:02}", enumeration.members.size()) << std::endl;
				stream << "enum class " << Identifier::Sanitize(enumeration.cppName) << " : " << enumeration.type << std::endl;
				stream << "{" << std::endl;

				size_t memberNumber = 0;
				std::vector<std::string> usedNames;

				for (const auto& [memberName, memberValue] : enumeration.members)
				{
					memberNumber++;

					std::string name = Identifier::Sanitize(memberName);

					if (std::ranges::find(usedNames, name) != usedNames.end())
						name += std::to_string(memberNumber);

					usedNames.push_back(name);

					stream << std::format("\t{:<80} = {}{}", name, Identifier::EnumValue(enumeration.type, memberValue), memberNumber == enumeration.members.size() ? "" : ",") << std::endl;
				}

				stream << "};\n\n";
			}
		}

		void WritePackage(std::ostream& stream, const Reflection::Package& package, std::vector<std::string>& allNames, const MemberDecryption& memberDecryption)
		{
			for (const auto* dependency : package.dependencyPackages)
				stream << "/// dependency: " << dependency->packageName << std::endl;

			stream << "\n";

			WriteStructs(stream, package.combinedStructsAndClasses, allNames, memberDecryption);
			WriteEnums(stream, package.enums);
		}

		bool WriteTemplate(const std::filesystem::path& mdkRoot)
		{
			for (const auto& file : MdkTemplate::Files())
			{
				const auto path = mdkRoot / std::filesystem::path(file.path);

				std::error_code errorCode;
				std::filesystem::create_directories(path.parent_path(), errorCode);

				std::ofstream stream(path, std::ios::binary);
				if (!stream)
				{
					Logger::Log(LogLevel::Error, "MDK GEN", "Failed to open %s", path.string().c_str());
					return false;
				}

				stream.write(file.contents.data(), static_cast<std::streamsize>(file.contents.size()));
				stream.close();

				if (path.extension() == ".sh")
					std::filesystem::permissions(path, std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec | std::filesystem::perms::others_exec, std::filesystem::perm_options::add, errorCode);
			}

			return true;
		}

		bool HasLevelCollection(const Reflection::Database& database)
		{
			for (const auto& package : database.Packages())
			{
				for (const auto* structure : package.combinedStructsAndClasses)
				{
					if (structure->fullName != "/Script/Engine.LevelCollection")
						continue;

					return std::ranges::any_of(structure->definedMembers, [](const Reflection::Member& member)
					                           { return member.name == "PersistentLevel" && !member.missed; });
				}
			}

			return false;
		}

		bool WriteGameInfo(const std::filesystem::path& path, const Reflection::Database& database, const EngineConfig& config, const TestTarget& testTarget)
		{
			std::ofstream stream(path);
			if (!stream)
			{
				Logger::Log(LogLevel::Error, "MDK GEN", "Failed to open %s", path.string().c_str());
				return false;
			}

			stream << "#pragma once\n\n";
			stream << "#include <cstdint>\n\n";
			stream << std::format("#define MDK_HAS_LEVEL_COLLECTION {}\n\n", HasLevelCollection(database) ? 1 : 0);
			stream << "namespace GameInfo\n{\n";
			stream << std::format("\tconstexpr const char* processName = \"{}\";\n", testTarget.processName);
			stream << std::format("\tconstexpr uint64_t gWorldRva = 0x{:X};\n", testTarget.gWorldRva);
			stream << std::format("\tconstexpr const char* engineVersion = \"{}\";\n", EngineVersionName(config.version));
			stream << "}\n";

			return true;
		}

		std::ofstream OpenFile(const std::filesystem::path& path)
		{
			std::error_code errorCode;
			std::filesystem::create_directories(path.parent_path(), errorCode);

			std::ofstream stream(path);
			if (!stream)
				Logger::Log(LogLevel::Error, "MDK GEN", "Failed to open %s", path.string().c_str());

			return stream;
		}

		int WorldLevelCollectionsOffset(const Reflection::Database& database)
		{
			for (const auto& package : database.Packages())
			{
				for (const auto* structure : package.combinedStructsAndClasses)
				{
					if (structure->fullName != "/Script/Engine.World")
						continue;

					for (const auto& member : structure->definedMembers)
					{
						if (member.name == "LevelCollections" && !member.missed)
							return member.offset;
					}
				}
			}

			return -1;
		}

		bool WriteRuntimeLayout(const std::filesystem::path& path, const Reflection::Database& database, const EngineConfig& config, const MemberOffsets& offsets, const TestTarget& testTarget)
		{
			auto stream = OpenFile(path);
			if (!stream)
				return false;

			const auto& objectArray = config.objectArray;
			const auto& namePool = config.namePool;

			const auto namePoolKind = std::string(NamePoolKindName(namePool.kind));
			std::string namePoolKindName;

			for (const auto& part : std::views::split(namePoolKind, '-'))
			{
				std::string word(part.begin(), part.end());
				word[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(word[0])));
				namePoolKindName += word;
			}

			stream << "#pragma once\n\n";
			stream << "#include <cstdint>\n\n";
			stream << "namespace MDKLayout\n{\n";
			stream << "\tenum class NamePoolKind\n\t{\n\t\tPool,\n\t\tLegacyFlat,\n\t\tLegacyChunked,\n\t\tLegacyChunkTable,\n\t};\n\n";

			stream << std::format("\tconstexpr uint64_t gObjectsRva = 0x{:X};\n", testTarget.gObjectsRva);
			stream << std::format("\tconstexpr uint64_t gNamesRva = 0x{:X};\n", testTarget.gNamesRva);
			stream << std::format("\tconstexpr uint64_t gWorldRva = 0x{:X};\n\n", testTarget.gWorldRva);

			stream << std::format("\tconstexpr bool objectsChunked = {};\n", objectArray.chunked);
			stream << std::format("\tconstexpr bool objectsInlineChunks = {};\n", objectArray.inlineChunks);
			stream << std::format("\tconstexpr bool objectsPackedItems = {};\n", objectArray.packedItems);
			stream << std::format("\tconstexpr int objectsOffset = 0x{:X};\n", objectArray.objectsOffset);
			stream << std::format("\tconstexpr int numElementsOffset = 0x{:X};\n", objectArray.numElementsOffset);
			stream << std::format("\tconstexpr int elementsPerChunk = 0x{:X};\n", objectArray.elementsPerChunk);
			stream << std::format("\tconstexpr int itemStride = {};\n", objectArray.itemStride);
			stream << std::format("\tconstexpr int objectPointerOffset = 0x{:X};\n", objectArray.objectPointerOffset);
			stream << std::format("\tconstexpr uint64_t chunkPadding = 0x{:X};\n", objectArray.chunkPadding);
			stream << std::format("\tconstexpr uint64_t pointerXorKey = 0x{:X};\n\n", objectArray.pointerXorKey);

			stream << std::format("\tconstexpr NamePoolKind namePoolKind = NamePoolKind::{};\n", namePoolKindName);
			stream << std::format("\tconstexpr int blocksOffset = 0x{:X};\n", namePool.blocksOffset);
			stream << std::format("\tconstexpr int entryHeaderOffset = 0x{:X};\n", namePool.entryHeaderOffset);
			stream << std::format("\tconstexpr int lengthShift = {};\n", namePool.lengthShift);
			stream << std::format("\tconstexpr int entryStride = {};\n", namePool.entryStride);
			stream << std::format("\tconstexpr int blockBits = {};\n", namePool.blockBits);
			stream << std::format("\tconstexpr int legacyChunksOffset = 0x{:X};\n", namePool.legacyChunksOffset);
			stream << std::format("\tconstexpr int legacyNameOffset = 0x{:X};\n", namePool.legacyNameOffset);
			stream << std::format("\tconstexpr bool casePreservingName = {};\n\n", config.features.casePreservingName);

			stream << std::format("\tconstexpr int nameSize = {};\n", offsets.name.record.size);
			stream << std::format("\tconstexpr int nameComparisonIndexOffset = {};\n", offsets.name.comparisonIndex);
			stream << std::format("\tconstexpr int nameNumberOffset = {};\n", offsets.name.number);
			stream << std::format("\tconstexpr int nameDisplayIndexOffset = {};\n\n", offsets.name.displayIndex);

			stream << std::format("\tconstexpr int objectClassOffset = 0x{:X};\n", offsets.object.classPrivate);
			stream << std::format("\tconstexpr int objectOuterOffset = 0x{:X};\n", offsets.object.outerPrivate);
			stream << std::format("\tconstexpr int objectNameOffset = 0x{:X};\n", offsets.object.namePrivate);
			stream << std::format("\tconstexpr int structSuperOffset = 0x{:X};\n", offsets.structure.superStruct);
			stream << std::format("\tconstexpr int worldLevelCollectionsOffset = {};\n", WorldLevelCollectionsOffset(database));
			stream << "}\n";

			return true;
		}

		void WriteValueFunction(std::ostream& stream, const std::string& apiName, const std::string& body)
		{
			stream << std::format("\n\tinline uint64_t {}([[maybe_unused]] const uint64_t value, [[maybe_unused]] const uint64_t address)\n\t{{\n\t\treturn {};\n\t}}\n", apiName, body);
		}

		bool WriteDecryption(const std::filesystem::path& path, const MemberOffsets& offsets, const DecryptionCode& decryption)
		{
			auto stream = OpenFile(path);
			if (!stream)
				return false;

			const auto hasHook = [&decryption](const std::string_view hookName)
			{
				return std::ranges::contains(decryption.hooks, hookName);
			};

			stream << "#pragma once\n\n";
			stream << "#include \"MDK/Memory.hpp\"\n\n";
			stream << "#include <bit>\n#include <cstdint>\n#include <initializer_list>\n#include <tuple>\n#include <unordered_map>\n\n";

			stream << "namespace MDKDecryption\n{" << DecryptionHelpers << "}\n\n";

			if (!decryption.source.empty())
				stream << "namespace MDKDecryption::Script\n{\n"
				       << decryption.source << "}\n\n";

			stream << "namespace MDKDecryption\n{\n";
			stream << std::format("\tconstexpr bool hasCharacterHook = {};\n", hasHook(Decryption::characterHookName));
			stream << std::format("\tconstexpr bool hasItemAddressHook = {};\n\n", hasHook("GObjects.ItemAddress"));

			stream << "\tinline void Initialize()\n\t{\n";
			if (!decryption.source.empty())
				stream << "\t\tScript::InitializeScript();\n";
			stream << "\t}\n";

			for (const auto pointName : Decryption::pointNames)
				WriteValueFunction(stream, ApiName(pointName), hasHook(pointName) ? std::format("Script::{}(value, address)", HookFunctionName(pointName)) : "value");

			stream << "\n\tinline uint64_t FNameCharacter([[maybe_unused]] const uint64_t character, [[maybe_unused]] const uint64_t position, [[maybe_unused]] const uint64_t length, [[maybe_unused]] const bool wide)\n\t{\n";
			stream << (hasHook(Decryption::characterHookName) ? std::format("\t\treturn Script::{}(character, position, length, wide);\n", HookFunctionName(Decryption::characterHookName)) : "\t\treturn character;\n");
			stream << "\t}\n";

			std::string fieldCode;

			const std::pair<std::string_view, int> nameFields[] = {
				{ "FName.ComparisonIndex", offsets.name.comparisonIndex },
				{ "FName.Number", offsets.name.number },
				{ "FName.DisplayIndex", offsets.name.displayIndex },
			};

			for (const auto& [fieldName, fieldOffset] : nameFields)
			{
				if (!hasHook(fieldName) || fieldOffset < 0)
					continue;

				if (fieldOffset + 4 > 8)
				{
					Logger::Log(LogLevel::Warning, "MDK GEN", "%s is outside the first 8 bytes of FName and isn't decrypted in the MDK", std::string(fieldName).c_str());
					continue;
				}

				const int shift = fieldOffset * 8;

				fieldCode += "\n";
				fieldCode += std::format("\t\tconst uint64_t {0}Field = Script::{1}((record >> {2}) & 0xFFFFFFFF, address + {3}) & 0xFFFFFFFF;\n", ApiName(fieldName), HookFunctionName(fieldName), shift, fieldOffset);
				fieldCode += std::format("\t\trecord = (record & ~(0xFFFFFFFFull << {0})) | ({1}Field << {0});\n", shift, ApiName(fieldName));
			}

			if (fieldCode.empty())
				WriteValueFunction(stream, "FNameRecord", "value");
			else
				stream << "\n\tinline uint64_t FNameRecord(const uint64_t value, const uint64_t address)\n\t{\n\t\tuint64_t record = value;\n"
				       << fieldCode << "\n\t\treturn record;\n\t}\n";

			std::set<std::string> memberFunctions(std::begin(RuntimeMembers), std::end(RuntimeMembers));

			for (const auto& hook : decryption.hooks)
			{
				if (!hook.starts_with("FName.") && !std::ranges::contains(Decryption::pointNames, hook))
					memberFunctions.insert(hook);
			}

			for (const auto& member : memberFunctions)
			{
				std::string body = hasHook(member) ? std::format("Script::{}(value, address)", HookFunctionName(member)) : "value";

				if (std::ranges::contains(NameMembers, member))
					body = std::format("FNameRecord({}, address)", body);

				WriteValueFunction(stream, ApiName(member), body);
			}

			stream << "}\n";

			return true;
		}

		bool WriteBasicType(const Reflection::Database& database, const EngineConfig& config, const std::filesystem::path& path)
		{
			std::ofstream stream(path);
			if (!stream)
			{
				Logger::Log(LogLevel::Error, "MDK GEN", "Failed to open %s", path.string().c_str());
				return false;
			}

			auto definitions = BasicType::Definitions(config, false, BasicType::TextSize(database));
			std::erase_if(definitions, [](const BasicType::DefinedStruct& definition)
			              { return std::ranges::contains(LibraryTypes, definition.name); });

			std::vector<std::string> missingDefinitions = database.UnknownTypes();
			std::erase_if(missingDefinitions, [](const std::string& name)
			              { return std::ranges::contains(LibraryTypes, name); });

			for (const auto& definition : definitions)
			{
				if (const auto it = std::ranges::find(missingDefinitions, definition.name); it != missingDefinitions.end())
					missingDefinitions.erase(it);
			}

			WriteCredits(stream);
			stream << "#pragma once\n\n";
			stream << "/// This file contains all definitions of structs that werent defined automatically.\n\n";
			stream << "\n\n";

			for (const auto& missingDefinition : missingDefinitions)
			{
				Logger::Log(LogLevel::Info, "MDK GEN", "Info: Missing definition for struct %s", missingDefinition.c_str());
				stream << "//TODO: Define " << missingDefinition << "!\n\n\n";
			}

			for (const auto& definition : definitions)
			{
				stream << "/// Definition for " << definition.name << "\n";
				stream << definition.definition << "\n\n";
			}

			return true;
		}
	}

	bool Generate(const Reflection::Database& database, const EngineConfig& config, const std::filesystem::path& outputDirectory, const TestTarget& testTarget, DumpProgress& progress)
	{
		Logger::Log(LogLevel::Info, "MDK GEN", "Baking MDK...");

		const auto mdkRoot = outputDirectory / "MDK";
		const auto packageDirectory = mdkRoot / "Packages";

		if (!PrepareDirectory(mdkRoot) || !PrepareDirectory(packageDirectory))
			return false;

		if (!WriteTemplate(mdkRoot) || !WriteGameInfo(mdkRoot / "Test" / "GameInfo.hpp", database, config, testTarget))
			return false;

		auto offsets = MemberOffsets::Compute(config);
		offsets.ApplyOverrides(config.memberOffsetOverrides);

		if (!WriteDecryption(mdkRoot / "Runtime" / "Decryption.hpp", offsets, testTarget.decryption) || !WriteRuntimeLayout(mdkRoot / "Runtime" / "Layout.hpp", database, config, offsets, testTarget))
			return false;

		const auto memberDecryption = CollectMemberDecryption(testTarget.decryption);

		std::ofstream masterHeader(mdkRoot / "MDKImports.h");
		if (!masterHeader)
		{
			Logger::Log(LogLevel::Error, "MDK GEN", "Failed to open %s", (mdkRoot / "MDKImports.h").string().c_str());
			return false;
		}

		masterHeader << MasterHeaderPreamble;
		masterHeader << "#include \"Runtime/Decryption.hpp\"\n\n";

		std::vector<PackageSorter::MergedPackage> mergedPackages;
		const auto sortedPackages = PackageSorter::Sort(database, mergedPackages, progress);

		if (progress.IsCancelled())
			return false;

		Logger::Log(LogLevel::Debug, "MDK GEN", "------sorted packages------");
		for (const auto* merged : sortedPackages)
			Logger::Log(LogLevel::Debug, "MDK GEN", "%s", merged->package.packageName.c_str());
		Logger::Log(LogLevel::Debug, "MDK GEN", "---------------------------");

		progress.Begin(static_cast<int64_t>(sortedPackages.size()));

		std::vector<std::string> allNames;
		int tooLongNames = 0;

		for (const auto* merged : sortedPackages)
		{
			if (progress.IsCancelled())
				return false;

			std::string packageName = merged->package.packageName;
			if (packageName.length() > 100)
			{
				packageName = "tooLongPackage_" + std::to_string(tooLongNames++);
				masterHeader << "// Package name has been changed because the name was too long. Original name:" << std::endl;
				masterHeader << "// " << merged->package.packageName << std::endl;
			}

			Logger::Log(LogLevel::Info, "MDK GEN", "Baking package %s", packageName.c_str());

			masterHeader << "#include \"Packages/" + packageName + ".h\"" << std::endl;

			if (merged->package.packageName == "BasicType")
			{
				if (!WriteBasicType(database, config, packageDirectory / "BasicType.h"))
					return false;
			}
			else
			{
				std::ofstream packageStream(packageDirectory / (packageName + ".h"));
				WriteCredits(packageStream);
				packageStream << "#pragma once\n";
				WritePackage(packageStream, merged->package, allNames, memberDecryption);
			}

			progress.Advance();
		}

		masterHeader << "\n#include \"Runtime/Runtime.hpp\"\n";

		progress.Finish();
		return true;
	}

	std::string HookFunctionName(const std::string_view hookName)
	{
		return "Decrypt" + ApiName(hookName);
	}
}
