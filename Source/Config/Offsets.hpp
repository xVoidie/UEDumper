#pragma once

#include "Common/Common.hpp"

enum OffsetFlags
{
	OFFSET_LIVE_EDITOR = 1 << 0,
	OFFSET_DS = 1 << 1,
	OFFSET_ADDRESS = 1 << 2,
	OFFSET_SIGNATURE = 1 << 3,
	OFFSET_SIG_RVA = 1 << 4,
	OFFSET_SIG_DIR = 1 << 5,
	OFFSET_SINGNATURE_DIRECT = OFFSET_SIGNATURE | OFFSET_SIG_DIR,
	OFFSET_SIGNATURE_FOLLOW = OFFSET_SIGNATURE | OFFSET_SIG_RVA,
};

struct Offset
{
	int flag = -1;
	std::string name = "";
	uint64_t offset = 0;

	const char* sig = "";
	std::string mask = "";

	std::string pattern = "";

	operator bool() const { return flag != -1; }

	std::string getPattern() const
	{
		if (!pattern.empty() || !sig)
			return pattern;

		return std::string(sig, mask.length());
	}

	std::string formatPattern() const
	{
		const auto bytes = getPattern();

		std::string text;

		for (size_t i = 0; i < mask.length() && i < bytes.length(); i++)
		{
			if (i > 0)
				text += ' ';

			if (mask[i] != 'x')
			{
				text += '?';
				continue;
			}

			char byteText[3];
			std::snprintf(byteText, sizeof(byteText), "%02X", static_cast<uint8_t>(bytes[i]));
			text += byteText;
		}

		return text;
	}

	bool parsePattern(const std::string& text)
	{
		std::string parsedPattern;
		std::string parsedMask;

		std::istringstream tokens(text);
		std::string token;

		while (tokens >> token)
		{
			if (token == "?" || token == "??")
			{
				parsedPattern += '\0';
				parsedMask += '?';
				continue;
			}

			if (token.length() > 2 || token.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
				return false;

			parsedPattern += static_cast<char>(std::stoul(token, nullptr, 16));
			parsedMask += 'x';
		}

		if (parsedMask.empty())
			return false;

		pattern = parsedPattern;
		mask = parsedMask;
		sig = nullptr;

		return true;
	}

	nlohmann::json toJson() const
	{
		nlohmann::json j;
		j["flag"] = flag;
		j["name"] = name;
		j["offset"] = offset;
		nlohmann::json jSig = nlohmann::json::array();
		for (const char byte : getPattern())
			jSig.push_back(static_cast<uint8_t>(byte));

		j["sig"] = jSig;
		j["mask"] = mask;
		return j;
	}

	static Offset fromJson(const nlohmann::json& json)
	{
		Offset o;
		o.flag = json["flag"];
		o.name = json["name"];
		o.offset = json["offset"];
		o.mask = json["mask"];
		o.sig = nullptr;

		for (const uint8_t byte : json["sig"])
			o.pattern += static_cast<char>(byte);

		return o;
	}
};

inline std::vector<Offset> setOffsets()
{
	std::vector<Offset> offsets;

	offsets.push_back({ OFFSET_ADDRESS | OFFSET_DS, "OFFSET_GNAMES", 0xDEADBEEF });
	offsets.push_back({ OFFSET_ADDRESS | OFFSET_DS, "OFFSET_GOBJECTS", 0xDEADBEEF });
	offsets.push_back({ OFFSET_ADDRESS | OFFSET_DS | OFFSET_LIVE_EDITOR, "OFFSET_GWORLD", 0xDEADBEEF });

	return offsets;
}

#define SHOW_README_IF_OFFSETS_ARE_VALUE 0xDEADBEEF
