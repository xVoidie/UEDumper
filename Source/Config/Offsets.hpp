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

	operator bool() const { return flag != -1; }

	nlohmann::json toJson() const
	{
		nlohmann::json j;
		j["flag"] = flag;
		j["name"] = name;
		j["offset"] = offset;
		nlohmann::json jSig;
		for (int i = 0; i < mask.length(); i++)
		{
			const uint8_t b = *(sig + i);
			jSig.push_back(b);
		}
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
		nlohmann::json jSig = json["sig"];
		char* sig = new char[o.mask.length()];
		int i = 0;
		for (const uint8_t byte : jSig)
		{
			sig[i++] = byte;
		}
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
