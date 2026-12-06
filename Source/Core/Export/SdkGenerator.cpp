#include "Core/Export/SdkGenerator.hpp"

#include "Core/Base/Logger.hpp"
#include "Core/Export/BasicType.hpp"
#include "Core/Export/FeatureFlags.hpp"
#include "Core/Export/Identifier.hpp"
#include "Core/Export/PackageSorter.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <fstream>
#include <set>
#include <string>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace SdkGenerator
{
	namespace
	{
		constexpr uint64_t OutParmFlag = 0x0000000000000100;

		constexpr const char* MasterHeaderPreamble = R"(
/********************************************************
*                                                       *
*     SDK generated using UEDumper by Spuckwaffel.		*
*                                                       *
********************************************************/

/// Include this file into your project.
/// If there are still structs missing, read the Engine/Generation/BasicType file.
/// All manual defined structs are in BasicType.h

#include <string>

#define SDK_UNDEFINED(__ssize__, __cnt__, ...) char undefined##__cnt__[__ssize__]; //
#define __um(...) // x

)";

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
				Logger::Log(LogLevel::Error, "SDK GEN", "Failed to create directory %s: %s", directory.string().c_str(), errorCode.message().c_str());
				return false;
			}

			return true;
		}

		class PackageWriter
		{
		public:
			PackageWriter(const Reflection::Database& database, const int featureFlags, const std::unordered_map<std::string, std::string>& originalPackageToMerged)
			    : featureFlags(featureFlags), originalPackageToMerged(originalPackageToMerged), unknownTypes(database.UnknownTypes().begin(), database.UnknownTypes().end())
			{
			}

			void Write(std::ostream& stream, const Reflection::Package& package)
			{
				stream << "#pragma once\n";

				if (featureFlags & FeatureFlags::Sdk::AddIncludes)
				{
					for (const auto* dependency : package.dependencyPackages)
					{
						const auto mergedIt = originalPackageToMerged.find(dependency->packageName);
						const auto& packageName = mergedIt != originalPackageToMerged.end() ? mergedIt->second : dependency->packageName;

						stream << "#include \"" << packageName << ".h\"" << std::endl;
					}
				}
				else
				{
					for (const auto* dependency : package.dependencyPackages)
						stream << "/// dependency: " << dependency->packageName << std::endl;
				}

				stream << "\n";
				stream << "#pragma pack(push, 0x1)\n"
				       << std::endl;

				if (featureFlags & FeatureFlags::Sdk::ForwardDeclarations)
				{
					WriteForwardDeclarations(stream, package.combinedStructsAndClasses);
					stream << "\n";
				}

				WriteEnums(stream, package.enums);

				if (featureFlags & FeatureFlags::Sdk::StructsBeforeClasses)
				{
					std::vector<Reflection::Struct*> structs;
					std::vector<Reflection::Struct*> classes;

					for (auto* structure : package.combinedStructsAndClasses)
					{
						if (structure->isClass)
							classes.push_back(structure);
						else
							structs.push_back(structure);
					}

					WriteStructs(stream, structs);
					WriteStructs(stream, classes);
				}
				else
					WriteStructs(stream, package.combinedStructsAndClasses);

				stream << "#pragma pack(pop)\n\n"
				       << std::endl;

				if (featureFlags & FeatureFlags::Sdk::StaticAssertsObjectSize)
					WriteObjectSizeAsserts(stream, package.combinedStructsAndClasses);

				if (featureFlags & FeatureFlags::Sdk::StaticAssertsMembers)
					WriteMemberAsserts(stream, package.combinedStructsAndClasses);
			}

		private:
			static bool AnySubTypeUndefined(const Reflection::FieldType& type, const std::unordered_set<std::string>* unknownNames)
			{
				for (const auto& subType : type.subTypes)
				{
					if (unknownNames && unknownNames->contains(subType.name))
						return true;
					if (subType.clickable && !subType.info)
						return true;
					if (subType.kind == PropertyKind::Unknown)
						return true;
					if (!subType.subTypes.empty() && AnySubTypeUndefined(subType, unknownNames))
						return true;
				}

				return false;
			}

			static bool IsMemberUndefined(const Reflection::Member& member)
			{
				if (!member.type.info)
					return true;

				return AnySubTypeUndefined(member.type, nullptr);
			}

			bool AreParametersUndefined(const Reflection::Function& function) const
			{
				if (function.returnType.kind == PropertyKind::Unknown || unknownTypes.contains(function.returnType.name))
					return true;

				for (const auto& parameter : function.parameters)
				{
					if (parameter.type.kind == PropertyKind::Unknown || unknownTypes.contains(parameter.type.name))
						return true;
					if (AnySubTypeUndefined(parameter.type, &unknownTypes))
						return true;
				}

				return AnySubTypeUndefined(function.returnType, &unknownTypes);
			}

			static void WriteForwardDeclarations(std::ostream& stream, const std::vector<Reflection::Struct*>& structures)
			{
				std::set<std::string> declarations;

				for (const auto* structure : structures)
				{
					if (structure->isClass)
						declarations.insert("class " + Identifier::Sanitize(structure->cppName));
				}

				for (const auto& declaration : declarations)
					stream << declaration << ";" << std::endl;
			}

			static void WriteEnums(std::ostream& stream, const std::vector<Reflection::Enum>& enums)
			{
				std::unordered_set<std::string> definedEnums;

				for (const auto& enumeration : enums)
				{
					if (!definedEnums.insert(enumeration.cppName).second)
						continue;

					stream << "/// Enum " << enumeration.fullName << std::endl;
					stream << "/// " << std::format("Size: 0x{:02} ({} bytes)", enumeration.size, enumeration.size) << std::endl;
					stream << "enum class " << enumeration.cppName << " : " << enumeration.type << std::endl;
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

			void WriteFunctions(std::ostream& stream, const Reflection::Struct& structure) const
			{
				if (!structure.functions.empty())
					stream << "\n\n\t/// Functions" << std::endl;

				uint32_t vtableIndex = 0;
				std::unordered_set<std::string> generatedFunctions;

				for (const auto& function : structure.functions)
				{
					if (!generatedFunctions.insert(function.fullName).second)
					{
						Logger::Log(LogLevel::Warning, "SDK GEN", "WARNING: Duplicate function %s in struct %s. Skipping...", function.fullName.c_str(), structure.fullName.c_str());
						continue;
					}

					stream << "\t// Function " << function.fullName << std::endl;

					const bool writeBodies = featureFlags & FeatureFlags::Sdk::FunctionBodies;
					const bool addTypePrefix = !writeBodies;

					std::string signature = function.returnType.ToCpp(addTypePrefix) + " " + Identifier::Sanitize(function.cppName) + "(";
					std::string pointerTypes;
					std::string pointerArguments;
					std::unordered_set<std::string> usedNames;

					for (const auto& parameter : function.parameters)
					{
						std::string parameterType = parameter.type.ToCpp(addTypePrefix);

						if (parameter.arrayDim > 1)
							parameterType += "*";
						else if (parameter.propertyFlags & OutParmFlag)
							parameterType += "&";

						const std::string baseName = Identifier::Sanitize(parameter.name);
						std::string parameterName = baseName;

						int duplicateCounter = 0;
						while (usedNames.contains(parameterName))
							parameterName = baseName + std::to_string(++duplicateCounter);
						usedNames.insert(parameterName);

						signature += parameterType + " " + parameterName + ", ";
						pointerTypes += parameterType + ", ";
						pointerArguments += parameterName + ", ";
					}

					if (!function.parameters.empty())
					{
						signature.erase(signature.size() - 2);
						pointerTypes.erase(pointerTypes.size() - 2);
						pointerArguments.erase(pointerArguments.size() - 2);
					}

					if (writeBodies && !AreParametersUndefined(function))
					{
						signature += ")";
						stream << std::format("\t{} // [0x{:x}] {:<20} ", signature, function.binaryOffset, function.functionFlags) << std::endl;

						const std::string returnType = function.returnType.ToCpp();
						const bool isVoid = returnType == "void";

						stream << "\t{\n"
						       << "\t\ttypedef " << returnType << " (*FuncPtr)(" << pointerTypes << ");\n"
						       << "\t\tauto vtablePtr = reinterpret_cast<uintptr_t*>(vtable);\n"
						       << "\t\tauto func = reinterpret_cast<FuncPtr>(vtablePtr[" << vtableIndex << "]);\n"
						       << "\t\t" << (isVoid ? "" : "return ") << "func(" << pointerArguments << ");\n"
						       << "\t}" << std::endl;
					}
					else
					{
						signature += ");";
						stream << std::format("\t// {:<120} // [0x{:x}] {:<20} ", signature, function.binaryOffset, function.functionFlags) << std::endl;
					}

					vtableIndex++;
				}
			}

			void WriteStructs(std::ostream& stream, const std::vector<Reflection::Struct*>& structures)
			{
				for (const auto* structure : structures)
				{
					const std::string structName = Identifier::Sanitize(structure->cppName);

					if (std::ranges::find(allNames, structName) != allNames.end())
						continue;
					allNames.push_back(structName);

					stream << (structure->isClass ? "/// Class " : "/// Struct ") << structure->fullName << std::endl;

					const std::string alignment = structure->minAlignment > 0 ? std::to_string(structure->minAlignment) : "n/a";
					stream << "/// " << std::format("Size: 0x{:04X} ({} bytes) (0x{:06X} - 0x{:06X}) align {} MaxSize: 0x{:04X}", structure->size, structure->size, structure->InheritedSize(), structure->size, alignment, structure->maxSize) << std::endl;

					stream << (structure->isClass ? "class " : "struct ") << structName;

					if (structure->inherited && structure->isClass)
						stream << " : public " << Identifier::Sanitize(structure->supers[0]->cppName);
					else if (structure->inherited)
						stream << " : " << Identifier::Sanitize(structure->supers[0]->cppName);

					stream << "\n{ " << std::endl;

					if (structure->isClass)
						stream << "public:" << std::endl;

					std::vector<std::string> usedNames;
					int duplicateCounter = 0;

					for (size_t memberIndex = 0; memberIndex < structure->cookedMembers.size(); memberIndex++)
					{
						const auto& member = structure->CookedMember(memberIndex);

						std::string name = Identifier::Sanitize(member.name, true);

						if (name.empty())
							name = "noname";

						if (std::ranges::find(usedNames, name) != usedNames.end())
							name += std::to_string(duplicateCounter++);

						usedNames.push_back(name);

						std::string memberType = member.type.ToCpp();

						if (member.type.clickable && IsMemberUndefined(member))
						{
							memberType = "SDK_UNDEFINED(" + std::to_string(member.size) + "," + std::to_string(undefinedCount++) + ") /* " + memberType + " */";
							name = "__um(" + member.name + ")";
						}
						else if (member.arrayDim > 1)
							name += "[" + std::to_string(member.arrayDim) + "]";

						if (member.isBit)
							name += " : 1";

						const std::string declaration = std::format("{:<50} {};", memberType, name);

						if (member.isBit)
							stream << std::format("\t{:<110} // 0x{:04X}:{} (0x{:04X}) ", declaration, member.offset, member.bitOffset, member.size);
						else
							stream << std::format("\t{:<110} // 0x{:04X}   (0x{:04X}) ", declaration, member.offset, member.size);

						stream << " ";

						if (member.userEdited)
							stream << "USER-MODIFIED";
						else if (member.missed)
							stream << "MISSED";

						stream << std::endl;
					}

					WriteFunctions(stream, *structure);

					stream << "};\n\n";
				}
			}

			static void WriteObjectSizeAsserts(std::ostream& stream, const std::vector<Reflection::Struct*>& structures)
			{
				for (const auto* structure : structures)
				{
					uint64_t actualSize = static_cast<uint64_t>(structure->maxSize);

					if (structure->size == 1 && structure->maxSize == 0)
						actualSize = 1;

					stream << std::format("static_assert(sizeof({}) == 0x{:04X}); // {} bytes (0x{:06X} - 0x{:06X})", Identifier::Sanitize(structure->cppName), actualSize, structure->maxSize, structure->InheritedSize(), actualSize) << std::endl;
				}
			}

			static void WriteMemberAsserts(std::ostream& stream, const std::vector<Reflection::Struct*>& structures)
			{
				for (const auto* structure : structures)
				{
					const std::string structName = Identifier::Sanitize(structure->cppName);
					std::vector<std::string> usedNames;
					int duplicateCounter = 0;

					for (size_t memberIndex = 0; memberIndex < structure->cookedMembers.size(); memberIndex++)
					{
						const auto& member = structure->CookedMember(memberIndex);

						std::string name = Identifier::Sanitize(member.name, true);

						if (name.empty())
							name = "noname";

						if (std::ranges::find(usedNames, name) != usedNames.end())
							name += std::to_string(duplicateCounter++);

						name = Identifier::Sanitize(name);
						usedNames.push_back(name);

						if (IsMemberUndefined(member))
							continue;

						stream << std::format("static_assert(offsetof({}, {}) == 0x{:04X});", structName, name, member.offset) << std::endl;
					}
				}
			}

			int featureFlags;
			const std::unordered_map<std::string, std::string>& originalPackageToMerged;
			std::unordered_set<std::string> unknownTypes;
			std::vector<std::string> allNames;
			int undefinedCount = 0;
		};

		bool WriteBasicType(const Reflection::Database& database, const EngineConfig& config, const std::filesystem::path& path)
		{
			std::ofstream stream(path);
			if (!stream)
			{
				Logger::Log(LogLevel::Error, "SDK GEN", "Failed to open %s", path.string().c_str());
				return false;
			}

			const auto definitions = BasicType::Definitions(config);
			std::vector<std::string> missingDefinitions = database.UnknownTypes();

			for (const auto& definition : definitions)
			{
				if (const auto it = std::ranges::find(missingDefinitions, definition.name); it != missingDefinitions.end())
					missingDefinitions.erase(it);
			}

			stream << "#pragma once" << std::endl;
			stream << "#include <cstdint>" << std::endl;
			stream << "#include <locale>" << std::endl;

			WriteCredits(stream);
			stream << "/// This file contains all definitions of structs that werent defined automatically.\n\n";
			stream << "\n\n";

			if (!missingDefinitions.empty())
				stream << "///\n/// THERE ARE MISSING STRUCTS!! This will result in members having the SDK_UNDEFINED pragma!!!\n///\n\n";

			for (const auto& missingDefinition : missingDefinitions)
			{
				Logger::Log(LogLevel::Warning, "SDK GEN", "WARNING: SDK ERRORS WILL APPEAR!! Missing definition for struct %s!!!", missingDefinition.c_str());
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

	bool Generate(const Reflection::Database& database, const EngineConfig& config, const std::filesystem::path& outputDirectory, const int featureFlags, DumpProgress& progress)
	{
		Logger::Log(LogLevel::Info, "SDK GEN", "Baking SDK...");

		const auto sdkRoot = outputDirectory / "SDK";
		const auto packageDirectory = sdkRoot / "SDK";

		if (!PrepareDirectory(sdkRoot) || !PrepareDirectory(packageDirectory))
			return false;

		std::ofstream masterHeader(sdkRoot / "SDK.h");
		if (!masterHeader)
		{
			Logger::Log(LogLevel::Error, "SDK GEN", "Failed to open %s", (sdkRoot / "SDK.h").string().c_str());
			return false;
		}

		masterHeader << MasterHeaderPreamble;

		std::vector<PackageSorter::MergedPackage> mergedPackages;
		const auto sortedPackages = PackageSorter::Sort(database, mergedPackages, progress);

		if (progress.IsCancelled())
			return false;

		std::unordered_map<std::string, std::string> originalPackageToMerged;
		for (const auto& merged : mergedPackages)
		{
			for (const auto* sourcePackage : merged.mergedPackages)
				originalPackageToMerged.emplace(sourcePackage->packageName, merged.package.packageName);
		}

		Logger::Log(LogLevel::Debug, "SDK GEN", "------sorted packages------");
		for (const auto* merged : sortedPackages)
			Logger::Log(LogLevel::Debug, "SDK GEN", "%s", merged->package.packageName.c_str());
		Logger::Log(LogLevel::Debug, "SDK GEN", "---------------------------");

		progress.Begin(static_cast<int64_t>(sortedPackages.size()));

		PackageWriter writer(database, featureFlags, originalPackageToMerged);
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

			Logger::Log(LogLevel::Info, "SDK GEN", "Baking package %s", packageName.c_str());

			masterHeader << "#include \"SDK/" + packageName + ".h\"" << std::endl;

			if (merged->package.packageName == "BasicType")
			{
				if (!WriteBasicType(database, config, packageDirectory / "BasicType.h"))
					return false;
			}
			else
			{
				std::ofstream packageStream(packageDirectory / (packageName + ".h"));
				WriteCredits(packageStream);
				writer.Write(packageStream, merged->package);
			}

			progress.Advance();
		}

		progress.Finish();
		return true;
	}

	bool GeneratePackage(const Reflection::Database& database, const Reflection::Package& package, const std::filesystem::path& outputDirectory)
	{
		const auto path = outputDirectory / (package.packageName + ".h");

		std::ofstream stream(path);
		if (!stream)
		{
			Logger::Log(LogLevel::Error, "PACKAGE", "Failed to open %s", path.string().c_str());
			return false;
		}

		WriteCredits(stream);
		stream << "/// Package " + package.packageName << ".\n\n";

		const std::unordered_map<std::string, std::string> noMergedPackages;

		PackageWriter writer(database, FeatureFlags::Sdk::Stable, noMergedPackages);
		writer.Write(stream, package);

		Logger::Log(LogLevel::Info, "PACKAGE", "Saved Package %s to disk!", package.packageName.c_str());
		return true;
	}
}
