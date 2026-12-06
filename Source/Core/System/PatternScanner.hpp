#pragma once

#include "Core/System/BytePattern.hpp"
#include "Core/System/Process.hpp"

#include <cstdint>
#include <optional>
#include <vector>

class PatternScanner
{
public:
	explicit PatternScanner(const Process& process);

	[[nodiscard]] std::optional<uint64_t> Find(const BytePattern& pattern) const;

	[[nodiscard]] std::optional<uint64_t> FollowRelative(uint64_t instruction, int displacementOffset, int instructionSize) const;

private:
	struct CodeRegion
	{
		uint64_t start = 0;
		std::vector<uint8_t> bytes;
	};

	void ReadPeCodeRegions(uint64_t imageBase);

	void ReadElfCodeRegions(uint64_t imageBase);

	const Process& process;
	std::vector<CodeRegion> codeRegions;
};
