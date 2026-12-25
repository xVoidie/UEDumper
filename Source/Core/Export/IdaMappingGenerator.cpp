#include "Core/Export/IdaMappingGenerator.hpp"

#include "Core/Base/Logger.hpp"
#include "Core/Objects/UClass.hpp"

#include <algorithm>
#include <bit>
#include <cctype>
#include <cstdint>
#include <format>
#include <fstream>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace IdaMappingGenerator
{
	namespace
	{
		static_assert(std::endian::native == std::endian::little);

		constexpr uint8_t fileMagic = 0xD7;
		constexpr uint8_t versionWithExecSignatures = 2;
		constexpr uint32_t invalidStringOffset = 0xFFFFFFFF;
		constexpr uint8_t noBitField = 0xFF;
		constexpr uint32_t staticFunctionFlag = 0x2000;
		constexpr uint64_t maximumRva = 0xFFFFFFFF;
		constexpr uint64_t outParameterFlag = 0x100;
		constexpr uint64_t referenceParameterFlag = 0x8000000;
		constexpr size_t maximumStringLength = 0xFFFF;
		constexpr char fieldSeparator = '\x1f';
		constexpr char parameterSeparator = '\x1e';

		constexpr std::string_view processEventType = "void __fastcall (*)(UObject *This, UFunction *Function, void *Params);";

		class ByteWriter
		{
		public:
			template <typename T>
			void Write(const T value)
			{
				data.append(reinterpret_cast<const char*>(&value), sizeof(T));
			}

			void WriteBytes(const std::string_view bytes) { data.append(bytes); }

			[[nodiscard]] const std::string& Data() const { return data; }

			[[nodiscard]] uint32_t Size() const { return static_cast<uint32_t>(data.size()); }

		private:
			std::string data;
		};

		class StringTable
		{
		public:
			uint32_t Add(const std::string& text)
			{
				const auto found = offsets.find(text);
				if (found != offsets.end())
					return found->second;

				const auto offset = writer.Size();
				const auto length = std::min(text.size(), maximumStringLength);

				writer.Write(static_cast<uint16_t>(length));
				writer.WriteBytes(std::string_view(text).substr(0, length));

				offsets.emplace(text, offset);

				return offset;
			}

			[[nodiscard]] const ByteWriter& Writer() const { return writer; }

		private:
			ByteWriter writer;
			std::unordered_map<std::string, uint32_t> offsets;
		};

		struct Section
		{
			ByteWriter writer;
			uint32_t count = 0;
		};

		std::pair<std::string, bool> IdaType(const Reflection::FieldType& type)
		{
			std::string name = type.name;
			bool isPointer = type.IsPointer();

			if (name.ends_with('*'))
			{
				isPointer = true;
				name.erase(name.find_last_not_of('*') + 1);
			}

			static const std::unordered_map<std::string_view, std::string_view> primitiveTypes{
				{ "int8_t", "__int8" },
				{ "uint8_t", "unsigned __int8" },
				{ "int16_t", "__int16" },
				{ "uint16_t", "unsigned __int16" },
				{ "int32_t", "int" },
				{ "uint32_t", "unsigned int" },
				{ "int64_t", "__int64" },
				{ "uint64_t", "unsigned __int64" },
				{ "float", "float" },
				{ "double", "double" },
				{ "bool", "bool" },
				{ "char", "char" },
				{ "wchar_t", "wchar_t" },
			};

			const auto primitive = primitiveTypes.find(name);
			if (primitive != primitiveTypes.end())
				return { std::string(primitive->second), isPointer };

			const bool isEnum = name.size() >= 2 && name[0] == 'E' && std::isupper(static_cast<unsigned char>(name[1]));
			if (isEnum)
				return { name, isPointer };

			return { "struct " + name, isPointer };
		}

		std::string MangledName(const std::string& className, const std::string& functionName)
		{
			return std::format("_ZN{}{}{}{}Ev", className.size(), className, functionName.size(), functionName);
		}

		std::pair<std::string, bool> SignatureType(const Reflection::FieldType& type)
		{
			auto text = type.ToCpp(false);
			const bool isPointer = text.ends_with('*');

			std::erase(text, '*');
			std::erase(text, '&');

			return { text, isPointer };
		}

		std::string FallbackSignature(const Reflection::Function& function)
		{
			const auto [returnType, returnIsPointer] = SignatureType(function.returnType);
			const bool isStatic = function.flags & staticFunctionFlag;

			std::string signature = std::format("{}{}{}{}{}", returnType, fieldSeparator, returnIsPointer ? 1 : 0, fieldSeparator, isStatic ? 1 : 0);

			for (const auto& parameter : function.parameters)
			{
				const auto [parameterType, typeIsPointer] = SignatureType(parameter.type);
				const bool isReference = parameter.propertyFlags & (outParameterFlag | referenceParameterFlag);

				signature += std::format("{}{}{}{}{}{}{}1", parameterSeparator, parameterType, fieldSeparator, parameter.name, fieldSeparator, typeIsPointer || isReference ? 1 : 0, fieldSeparator);
			}

			return signature;
		}

		void WriteEnum(Section& section, StringTable& strings, const Reflection::Enum& enumeration)
		{
			if (enumeration.cppName.empty())
				return;

			const bool hasKnownSize = enumeration.size == 1 || enumeration.size == 2 || enumeration.size == 4 || enumeration.size == 8;

			section.writer.Write(strings.Add(enumeration.cppName));
			section.writer.Write(static_cast<uint8_t>(hasKnownSize ? enumeration.size : 1));
			section.writer.Write(static_cast<int32_t>(enumeration.members.size()));

			for (const auto& [valueName, value] : enumeration.members)
			{
				section.writer.Write(strings.Add(valueName));
				section.writer.Write(value);
			}

			section.count++;
		}

		void WriteStruct(Section& section, StringTable& strings, const Reflection::Struct& structure)
		{
			if (structure.cppName.empty())
				return;

			const auto* super = structure.supers.empty() ? nullptr : structure.supers.front();
			const int superSize = super ? super->size : 0;
			const int baseSize = superSize > 0 && superSize <= structure.size ? superSize : 0;
			const int localSize = structure.size - baseSize;

			std::vector<std::pair<const Reflection::Member*, int>> members;

			for (const auto& member : structure.definedMembers)
			{
				const int localOffset = member.offset - baseSize;

				const bool fits = localOffset >= 0 && localOffset <= localSize && member.size >= 0 && member.size <= localSize - localOffset;

				if (!member.missed && !member.name.empty() && fits)
					members.emplace_back(&member, localOffset);
			}

			section.writer.Write(strings.Add(structure.cppName));
			section.writer.Write(super ? strings.Add(super->cppName) : invalidStringOffset);
			section.writer.Write(static_cast<int32_t>(localSize));
			section.writer.Write(int32_t{ 0 });
			section.writer.Write(static_cast<int32_t>(members.size()));

			for (const auto& [member, localOffset] : members)
			{
				const auto [typeName, isPointer] = IdaType(member->type);

				section.writer.Write(strings.Add(typeName));
				section.writer.Write(strings.Add(member->name));
				section.writer.Write(static_cast<int32_t>(localOffset));
				section.writer.Write(static_cast<int32_t>(member->size));
				section.writer.Write(int32_t{ 1 });
				section.writer.Write(static_cast<uint8_t>(isPointer ? 1 : 0));
				section.writer.Write(member->isBit ? static_cast<uint8_t>(member->bitOffset & 0xFF) : noBitField);
			}

			section.count++;
		}

		void WriteGlobal(Section& section, StringTable& strings, const EngineConfig& config, const std::string& name, const std::string& type, const std::string& symbol, const uint64_t imageSize)
		{
			const auto* offset = config.FindOffset(name);

			if (!offset || offset->rva == 0)
				return;

			if (!offset->module.empty())
			{
				Logger::Log(LogLevel::Info, "IDAMAPPINGS", "Skipping the %s global: it lives in %s, and the mappings only hold addresses in the main module", name.c_str(), offset->module.c_str());
				return;
			}

			if (offset->rva >= imageSize)
				return;

			section.writer.Write(static_cast<uint32_t>(offset->rva));
			section.writer.Write(strings.Add(type));
			section.writer.Write(strings.Add(symbol));

			section.count++;
		}

		uint64_t VTableRva(Engine& engine, const Reflection::Struct& structure)
		{
			const auto& module = engine.GetProcess().MainModule();

			const auto defaultObject = UClass(&engine, structure.memoryAddress).DefaultObject();
			if (!defaultObject)
				return 0;

			const auto vtable = engine.GetProcess().Read<uint64_t>(defaultObject.Address());

			if (vtable < module.baseAddress || vtable >= module.baseAddress + module.size)
				return 0;

			return vtable - module.baseAddress;
		}

		void WriteVTables(Section& section, StringTable& strings, Engine& engine, const Reflection::Database& database)
		{
			std::unordered_map<const Reflection::Struct*, uint64_t> vtables;

			for (const auto& package : database.Packages())
			{
				for (const auto& structure : package.classes)
				{
					if (structure.memoryAddress)
						vtables.emplace(&structure, VTableRva(engine, structure));
				}
			}

			for (const auto& [structure, vtable] : vtables)
			{
				if (!vtable)
					continue;

				const auto* super = structure->supers.empty() ? nullptr : structure->supers.front();
				const auto superVTable = super ? vtables.find(super) : vtables.end();

				if (superVTable != vtables.end() && superVTable->second == vtable)
					continue;

				section.writer.Write(static_cast<uint32_t>(vtable));
				section.writer.Write(invalidStringOffset);
				section.writer.Write(strings.Add(structure->cppName + "_VFT"));

				section.count++;
			}
		}

		void WriteExecFunctions(Section& section, StringTable& strings, const Reflection::Struct& structure, const uint64_t imageSize)
		{
			for (const auto& function : structure.functions)
			{
				if (function.cppName.empty() || function.binaryOffset == 0 || function.binaryOffset >= imageSize)
					continue;

				section.writer.Write(strings.Add(MangledName(structure.cppName, "exec" + function.cppName)));
				section.writer.Write(strings.Add(structure.cppName + "::" + function.cppName));
				section.writer.Write(static_cast<uint32_t>(function.binaryOffset));
				section.writer.Write(invalidStringOffset);
				section.writer.Write(strings.Add(FallbackSignature(function)));

				section.count++;
			}
		}

		void WriteCustomExecFunctions(Section& section, StringTable& strings, const Reflection::Database& database, const uint64_t imageSize)
		{
			const auto functionCounts = database.CustomExecCounts();
			std::unordered_set<uint64_t> writtenOffsets;

			for (const auto& package : database.Packages())
			{
				for (const auto& structure : package.classes)
				{
					for (const auto& function : structure.functions)
					{
						const auto offset = function.customExecOffset;

						if (function.cppName.empty() || offset == 0 || offset >= imageSize || !writtenOffsets.insert(offset).second)
							continue;

						section.writer.Write(strings.Add(MangledName(structure.cppName, function.CustomExecName(functionCounts.at(offset)))));
						section.writer.Write(invalidStringOffset);
						section.writer.Write(static_cast<uint32_t>(offset));
						section.writer.Write(invalidStringOffset);
						section.writer.Write(invalidStringOffset);

						section.count++;
					}
				}
			}
		}
	}

	std::filesystem::path OutputPath(const std::filesystem::path& outputDirectory)
	{
		return outputDirectory / "IDAMappings" / "mappings.idmap";
	}

	bool Generate(const Reflection::Database& database, const EngineConfig& config, Engine* engine, const std::filesystem::path& outputDirectory, DumpProgress& progress)
	{
		const auto path = OutputPath(outputDirectory);

		std::error_code errorCode;
		std::filesystem::create_directories(path.parent_path(), errorCode);

		if (errorCode)
		{
			Logger::Log(LogLevel::Error, "IDAMAPPINGS", "Couldn't create %s: %s", path.parent_path().string().c_str(), errorCode.message().c_str());
			return false;
		}

		const uint64_t imageSize = engine ? std::min<uint64_t>(engine->GetProcess().MainModule().size, maximumRva) : maximumRva;

		progress.Begin(static_cast<int64_t>(database.Packages().size() * 2 + 1));

		StringTable strings;
		Section enums;
		Section structs;
		Section globals;
		Section vtables;
		Section execFunctions;

		for (const auto& package : database.Packages())
		{
			progress.Advance();

			for (const auto& enumeration : package.enums)
				WriteEnum(enums, strings, enumeration);

			for (const auto& structure : package.structs)
				WriteStruct(structs, strings, structure);
		}

		for (const auto& package : database.Packages())
		{
			progress.Advance();

			for (const auto& structure : package.classes)
			{
				WriteStruct(structs, strings, structure);
				WriteExecFunctions(execFunctions, strings, structure, imageSize);
			}
		}

		WriteCustomExecFunctions(execFunctions, strings, database, imageSize);

		const std::string namesType = config.namePool.kind == NamePoolKind::Pool ? "FNamePool" : "TNameEntryArray";

		WriteGlobal(globals, strings, config, "GObjects", "TUObjectArray", "GObjects", imageSize);
		WriteGlobal(globals, strings, config, "GNames", namesType, "GNames", imageSize);
		WriteGlobal(globals, strings, config, "GWorld", "UWorld*", "GWorld", imageSize);
		WriteGlobal(globals, strings, config, "GEngine", "UEngine*", "GEngine", imageSize);
		WriteGlobal(globals, strings, config, "WorldSignificanceManagers", "FScriptMap", "FSignificanceManagerModule::WorldSignificanceManagers", imageSize);
		WriteGlobal(globals, strings, config, "ProcessEvent", std::string(processEventType), "UObject::ProcessEvent", imageSize);

		if (engine)
			WriteVTables(vtables, strings, *engine, database);

		progress.Advance();

		constexpr uint32_t headerSize = 3 + 12 * sizeof(uint32_t);

		const auto& stringData = strings.Writer();

		uint32_t sectionOffset = headerSize + stringData.Size();

		ByteWriter header;
		header.Write(fileMagic);
		header.Write(versionWithExecSignatures);
		header.Write(uint8_t{ 0 });
		header.Write(stringData.Size());
		header.Write(headerSize);

		for (const auto* section : { &enums, &structs, &globals, &vtables, &execFunctions })
		{
			header.Write(section->count);
			header.Write(sectionOffset);

			sectionOffset += section->writer.Size();
		}

		std::ofstream file(path, std::ios::binary);
		if (!file)
		{
			Logger::Log(LogLevel::Error, "IDAMAPPINGS", "Couldn't open %s for writing", path.string().c_str());
			return false;
		}

		file << header.Data() << stringData.Data();

		for (const auto* section : { &enums, &structs, &globals, &vtables, &execFunctions })
			file << section->writer.Data();

		Logger::Log(LogLevel::Info, "IDAMAPPINGS", "Wrote %u enums, %u structs, %u globals, %u vtables and %u exec functions to %s", enums.count, structs.count, globals.count, vtables.count,
		            execFunctions.count, path.string().c_str());

		progress.Finish();

		return static_cast<bool>(file);
	}
}
