#include "Core/Export/MdkGenerator.hpp"

#include "Core/Base/Logger.hpp"
#include "Core/Export/BasicType.hpp"
#include "Core/Export/Identifier.hpp"
#include "Core/Export/MdkTemplate.hpp"
#include "Core/Export/PackageSorter.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <fstream>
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

		void WriteMembers(std::ostream& stream, const Reflection::Struct& structure)
		{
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

				if (IsStructType(member.type))
					stream << std::format("\t{:<110} OFFSET(GetStruct<T>, {{0x{:X}, {}, {}, {}}})", declaration, member.offset, member.size, isBit, member.bitOffset);
				else if (!member.type.clickable)
					stream << std::format("\t{:<110} OFFSET(Get<{}>, {{0x{:X}, {}, {}, {}}})", declaration, typeName, member.offset, member.size, isBit, member.bitOffset);
				else
					stream << std::format("\t{:<110} OFFSET(Get<T>, {{0x{:X}, {}, {}, {}}})", declaration, member.offset, member.size, isBit, member.bitOffset);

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

		void WriteStructs(std::ostream& stream, const std::vector<Reflection::Struct*>& structures, std::vector<std::string>& allNames)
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

				WriteMembers(stream, *structure);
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

					stream << std::format("\t{:<80} = {}{}", name, static_cast<int32_t>(memberValue), memberNumber == enumeration.members.size() ? "" : ",") << std::endl;
				}

				stream << "};\n\n";
			}
		}

		void WritePackage(std::ostream& stream, const Reflection::Package& package, std::vector<std::string>& allNames)
		{
			for (const auto* dependency : package.dependencyPackages)
				stream << "/// dependency: " << dependency->packageName << std::endl;

			stream << "\n";

			WriteStructs(stream, package.combinedStructsAndClasses, allNames);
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

		bool WriteGameInfo(const std::filesystem::path& path, const EngineConfig& config, const TestTarget& testTarget)
		{
			std::ofstream stream(path);
			if (!stream)
			{
				Logger::Log(LogLevel::Error, "MDK GEN", "Failed to open %s", path.string().c_str());
				return false;
			}

			stream << "#pragma once\n\n";
			stream << "#include <cstdint>\n\n";
			stream << "namespace GameInfo\n{\n";
			stream << std::format("\tconstexpr const char* processName = \"{}\";\n", testTarget.processName);
			stream << std::format("\tconstexpr uint64_t gWorldRva = 0x{:X};\n", testTarget.gWorldRva);
			stream << std::format("\tconstexpr const char* engineVersion = \"{}\";\n", EngineVersionName(config.version));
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

		if (!WriteTemplate(mdkRoot) || !WriteGameInfo(mdkRoot / "Test" / "GameInfo.hpp", config, testTarget))
			return false;

		std::ofstream masterHeader(mdkRoot / "MDKImports.h");
		if (!masterHeader)
		{
			Logger::Log(LogLevel::Error, "MDK GEN", "Failed to open %s", (mdkRoot / "MDKImports.h").string().c_str());
			return false;
		}

		masterHeader << MasterHeaderPreamble;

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
				WritePackage(packageStream, merged->package, allNames);
			}

			progress.Advance();
		}

		progress.Finish();
		return true;
	}
}
