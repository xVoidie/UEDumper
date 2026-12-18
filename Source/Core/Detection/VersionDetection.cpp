#include "Core/Detection/VersionDetection.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <format>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace
{
	constexpr uint64_t chunkSize = 0x1000000;
	constexpr uint64_t chunkOverlap = 0x100;
	constexpr size_t maximumVersionLength = 8;

	constexpr std::array<std::string_view, 3> branchPrefixes{
		"++UE4+Release-",
		"++UE5+Release-",
		"++depot+UE4-Releases+",
	};

	constexpr std::string_view fullVersionSuffix = "+++";

	std::string WidePattern(const std::string_view text)
	{
		std::string pattern;

		for (const char character : text)
		{
			pattern += character;
			pattern += '\0';
		}

		return pattern;
	}

	std::string ReadVersionText(const std::string_view bytes, const size_t start, const size_t stride)
	{
		std::string version;

		for (size_t position = start; position < bytes.size() && version.size() < maximumVersionLength; position += stride)
		{
			const char character = bytes[position];

			if (!std::isdigit(static_cast<unsigned char>(character)) && character != '.')
				break;

			version += character;
		}

		const auto separator = version.find('.');
		if (separator == std::string::npos)
			return {};

		const auto patchSeparator = version.find('.', separator + 1);

		return version.substr(0, patchSeparator);
	}

	std::optional<std::string> FindBranchVersion(const std::string_view bytes)
	{
		for (const auto prefix : branchPrefixes)
		{
			const auto widePrefix = WidePattern(prefix);

			for (const auto& [pattern, stride] : { std::pair(std::string(prefix), size_t{ 1 }), std::pair(widePrefix, size_t{ 2 }) })
			{
				const auto found = std::search(bytes.begin(), bytes.end(), std::boyer_moore_horspool_searcher(pattern.begin(), pattern.end()));

				if (found == bytes.end())
					continue;

				const auto start = static_cast<size_t>(found - bytes.begin()) + pattern.size();
				auto version = ReadVersionText(bytes, start, stride);

				if (!version.empty())
					return version;
			}
		}

		return std::nullopt;
	}

	std::optional<std::string> FindFullVersion(const std::string_view bytes)
	{
		const auto characterAt = [&bytes](const size_t position, const size_t stride)
		{
			if (stride == 1 || bytes[position + 1] == '\0')
				return bytes[position];

			return '\0';
		};

		const auto isDigit = [](const char character)
		{
			return std::isdigit(static_cast<unsigned char>(character)) != 0;
		};

		for (const auto& [pattern, stride] : { std::pair(std::string(fullVersionSuffix), size_t{ 1 }), std::pair(WidePattern(fullVersionSuffix), size_t{ 2 }) })
		{
			const std::boyer_moore_horspool_searcher searcher(pattern.begin(), pattern.end());

			for (auto found = std::search(bytes.begin(), bytes.end(), searcher); found != bytes.end(); found = std::search(found + 1, bytes.end(), searcher))
			{
				size_t position = static_cast<size_t>(found - bytes.begin());

				while (position >= stride && isDigit(characterAt(position - stride, stride)))
					position -= stride;

				if (position < stride || characterAt(position - stride, stride) != '-')
					continue;

				position -= stride;

				const size_t versionEnd = position;

				while (position >= stride && (isDigit(characterAt(position - stride, stride)) || characterAt(position - stride, stride) == '.'))
					position -= stride;

				std::string version;

				for (size_t character = position; character < versionEnd; character += stride)
					version += bytes[character];

				const bool knownMajor = version.starts_with("4.") || version.starts_with("5.");

				if (!knownMajor || std::ranges::count(version, '.') != 2)
					continue;

				return version.substr(0, version.find('.', 2));
			}
		}

		return std::nullopt;
	}
}

std::expected<EngineVersion, std::string> VersionDetection::Run(const Process& process)
{
	std::vector<Module> modules{ process.MainModule() };

	for (const auto& gameModule : process.GameModules())
	{
		std::string lowercaseName = gameModule.name;
		std::ranges::transform(lowercaseName, lowercaseName.begin(), [](const unsigned char character)
		                       { return static_cast<char>(std::tolower(character)); });

		if (lowercaseName.contains("-buildsettings-") || lowercaseName.contains("-core-"))
			modules.push_back(gameModule);
	}

	const auto regions = process.Regions();

	std::vector<char> buffer;

	for (const auto& module : modules)
	{
		const uint64_t moduleEnd = module.baseAddress + module.size;

		for (const auto& region : regions)
		{
			const uint64_t regionStart = std::max(region.baseAddress, module.baseAddress);
			const uint64_t regionEnd = std::min(region.baseAddress + region.size, moduleEnd);

			const bool isData = region.protection.size() >= 3 && region.protection[0] == 'r' && region.protection[2] != 'x';

			if (regionStart >= regionEnd || !isData)
				continue;

			for (uint64_t chunkStart = regionStart; chunkStart < regionEnd; chunkStart += chunkSize)
			{
				const uint64_t chunkEnd = std::min(chunkStart + chunkSize + chunkOverlap, regionEnd);

				buffer.resize(chunkEnd - chunkStart);

				if (!process.Read(chunkStart, buffer.data(), buffer.size()))
					continue;

				const std::string_view bytes(buffer.data(), buffer.size());
				auto versionText = FindBranchVersion(bytes);

				if (!versionText)
					versionText = FindFullVersion(bytes);

				if (!versionText)
					continue;

				const auto version = ParseEngineVersion(*versionText);

				if (!version)
					return std::unexpected(std::format("The game is built with Unreal Engine {}, which isn't supported (4.0 to 5.9). Pick the closest version in the engine config.", *versionText));

				return *version;
			}
		}
	}

	return std::unexpected("The engine version wasn't found in the game (no \"++UE4+Release-\", \"++UE5+Release-\" or \"++depot+UE4-Releases+\" branch string, and no \"X.Y.Z-CL+++\" engine version).");
}
