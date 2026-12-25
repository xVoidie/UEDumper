#pragma once

#include "Core/Layout/MemberOffsets.hpp"

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace DecryptionWriter
{
	struct DecryptionCode
	{
		std::string source;
		std::vector<std::string> hooks;
		std::vector<std::string> fieldHooks;
	};

	struct Target
	{
		std::string namespaceName;
		std::string includes;
		std::string memoryAccess;
	};

	[[nodiscard]] std::string ApiName(std::string_view hookName);

	[[nodiscard]] std::string HookFunctionName(std::string_view hookName);

	bool Write(const std::filesystem::path& path, const Target& target, const MemberOffsets& offsets, const DecryptionCode& decryption);
}
