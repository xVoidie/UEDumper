#pragma once

#include <optional>
#include <string_view>

enum class EngineVersion
{
	UE4_19,
	UE4_20,
	UE4_21,
	UE4_22,
	UE4_23,
	UE4_24,
	UE4_25,
	UE4_26,
	UE4_27,
	UE5_00,
	UE5_01,
	UE5_02,
	UE5_03,
	UE5_04,
	UE5_05,
	UE5_06,
	UE5_07,
};

std::string_view EngineVersionName(EngineVersion version);

std::optional<EngineVersion> ParseEngineVersion(std::string_view text);
