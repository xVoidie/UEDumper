#include "Core/Export/DecryptionWriter.hpp"

#include "Core/Base/Logger.hpp"
#include "Core/Engine/Decryption.hpp"

#include <algorithm>
#include <format>
#include <fstream>
#include <iterator>
#include <set>
#include <system_error>
#include <tuple>
#include <utility>

namespace DecryptionWriter
{
	namespace
	{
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
		uint64_t swapped = 0;

		for (size_t byte = 0; byte < sizeof(T); byte++)
			swapped |= ((value >> (byte * 8)) & 0xFF) << ((sizeof(T) - 1 - byte) * 8);

		return swapped;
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

	template <typename Element>
	class BasicTable
	{
	public:
		BasicTable() = default;

		BasicTable(const std::initializer_list<Element> values)
		{
			uint64_t key = 1;

			for (const auto& value : values)
				entries[key++] = value;
		}

		[[nodiscard]] Element Get(const uint64_t key) const
		{
			const auto found = entries.find(key);

			return found == entries.end() ? Element{} : found->second;
		}

		[[nodiscard]] bool Has(const uint64_t key) const { return entries.contains(key); }

		[[nodiscard]] uint64_t Length() const
		{
			uint64_t length = entries.size();

			while (length > 0 && !Has(length))
				length--;

			return length;
		}

		void Set(const uint64_t key, Element value) { entries[key] = std::move(value); }

		void Erase(const uint64_t key) { entries.erase(key); }

	private:
		std::unordered_map<uint64_t, Element> entries;
	};

	using Table = BasicTable<uint64_t>;

	using TextTable = BasicTable<std::string>;

	inline uint64_t TextPosition(const std::string& text, const uint64_t position)
	{
		return Signed(position) < 0 ? position + text.size() + 1 : position;
	}

	inline uint64_t TextByte(const std::string& text, const uint64_t position)
	{
		const uint64_t index = TextPosition(text, position) - 1;

		return index < text.size() ? static_cast<uint8_t>(text[index]) : 0;
	}

	inline std::string TextPart(const std::string& text, const uint64_t first, const uint64_t last)
	{
		const int64_t begin = std::max<int64_t>(Signed(TextPosition(text, first)), 1);
		const int64_t end = std::min<int64_t>(Signed(TextPosition(text, last)), static_cast<int64_t>(text.size()));

		return begin > end ? std::string() : text.substr(static_cast<size_t>(begin - 1), static_cast<size_t>(end - begin + 1));
	}

	inline std::string TextCharacters(const std::initializer_list<uint64_t> characters)
	{
		std::string text;

		for (const auto character : characters)
			text += static_cast<char>(character);

		return text;
	}

	inline std::string JoinText(const TextTable& parts, const std::string& separator)
	{
		const uint64_t length = parts.Length();
		std::string text;

		for (uint64_t index = 1; index <= length; index++)
			text += (index > 1 ? separator : std::string()) + parts.Get(index);

		return text;
	}
)";

		void WriteValueFunction(std::ostream& stream, const std::string& apiName, const std::string& body)
		{
			stream << std::format("\n\tinline uint64_t {}([[maybe_unused]] const uint64_t value, [[maybe_unused]] const uint64_t address)\n\t{{\n\t\treturn {};\n\t}}\n", apiName, body);
		}

	}

	std::string ApiName(const std::string_view hookName)
	{
		std::string name(hookName);
		std::erase(name, '.');

		return name;
	}

	std::string HookFunctionName(const std::string_view hookName)
	{
		return "Decrypt" + ApiName(hookName);
	}

	bool Write(const std::filesystem::path& path, const Target& target, const MemberOffsets& offsets, const DecryptionCode& decryption)
	{
		std::error_code errorCode;
		std::filesystem::create_directories(path.parent_path(), errorCode);

		std::ofstream stream(path);
		if (!stream)
		{
			Logger::Log(LogLevel::Error, "DECRYPTION", "Failed to open %s", path.string().c_str());
			return false;
		}

		const auto hasHook = [&decryption](const std::string_view hookName)
		{
			return std::ranges::contains(decryption.hooks, hookName);
		};

		stream << "#pragma once\n\n";
		stream << target.includes;
		stream << "#include <algorithm>\n#include <bit>\n#include <cstdint>\n#include <initializer_list>\n#include <string>\n#include <tuple>\n#include <unordered_map>\n#include <utility>\n\n";

		stream << "namespace " << target.namespaceName << "\n{\n"
		       << target.memoryAccess << DecryptionHelpers << "}\n\n";

		if (!decryption.source.empty())
			stream << "namespace " << target.namespaceName << "::Script\n{\n"
			       << decryption.source << "}\n\n";

		stream << "namespace " << target.namespaceName << "\n{\n";
		stream << std::format("\tconstexpr bool hasCharacterHook = {};\n", hasHook(Decryption::characterHookName));
		stream << std::format("\tconstexpr bool hasItemAddressHook = {};\n\n", hasHook("GObjects.ItemAddress"));

		stream << "\tinline void Initialize()\n\t{\n";
		if (!decryption.source.empty())
			stream << "\t\tstatic const bool initialized = []()\n\t\t{\n\t\t\tScript::InitializeScript();\n\t\t\treturn true;\n\t\t}();\n\n\t\t(void)initialized;\n";
		stream << "\t}\n";

		for (const auto pointName : Decryption::pointNames)
			WriteValueFunction(stream, ApiName(pointName), hasHook(pointName) ? std::format("Script::{}(value, address)", HookFunctionName(pointName)) : "value");

		stream << "\n\tinline uint64_t FNameCharacter([[maybe_unused]] const uint64_t character, [[maybe_unused]] const uint64_t position, [[maybe_unused]] const uint64_t length, [[maybe_unused]] const bool wide)\n\t{\n";
		stream << (hasHook(Decryption::characterHookName) ? std::format("\t\treturn Script::{}(character, position, length, wide);\n", HookFunctionName(Decryption::characterHookName)) : "\t\treturn character;\n");
		stream << "\t}\n";

		stream << "\n\tinline std::string FNameEntry(std::string bytes, [[maybe_unused]] const uint64_t index)\n\t{\n";
		stream << (hasHook(Decryption::nameEntryHook) ? std::format("\t\treturn Script::{}(std::move(bytes), index);\n", HookFunctionName(Decryption::nameEntryHook)) : "\t\treturn bytes;\n");
		stream << "\t}\n";

		std::string fieldCode;

		const std::tuple<std::string_view, int, int> nameFields[] = {
			{ "FName.ComparisonIndex", offsets.name.comparisonIndex, offsets.name.comparisonIndex },
			{ "FName.Number", offsets.name.number, offsets.name.DecodedNumberOffset() },
			{ "FName.DisplayIndex", offsets.name.displayIndex, offsets.name.displayIndex },
		};

		for (const auto& [fieldName, fieldOffset, decodedOffset] : nameFields)
		{
			if (!hasHook(fieldName) || fieldOffset < 0)
				continue;

			if (fieldOffset + 4 > 8 || decodedOffset + 4 > 8)
			{
				Logger::Log(LogLevel::Warning, "MDK GEN", "%s is outside the first 8 bytes of FName and isn't decrypted in the MDK", std::string(fieldName).c_str());
				continue;
			}

			const int shift = fieldOffset * 8;
			const int decodedShift = decodedOffset * 8;

			fieldCode += "\n";
			fieldCode += std::format("\t\tconst uint64_t {0}Field = Script::{1}((value >> {2}) & 0xFFFFFFFF, address + {3}) & 0xFFFFFFFF;\n", ApiName(fieldName), HookFunctionName(fieldName), shift, fieldOffset);
			fieldCode += std::format("\t\trecord = (record & ~(0xFFFFFFFFull << {0})) | ({1}Field << {0});\n", decodedShift, ApiName(fieldName));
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
}
