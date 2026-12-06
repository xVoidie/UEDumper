#pragma once

#include "Core/Engine/EngineVersion.hpp"

struct NamePoolLayout
{
	int blocksOffset = 0x10;
	int entryHeaderOffset = 0;
	int lengthShift = 6;
	int entryStride = 2;
	int blockBits = 16;
	int legacyChunksOffset = 0;
	int legacyNameOffset = 0x10;

	static NamePoolLayout Default(const EngineVersion version, const bool casePreservingName)
	{
		NamePoolLayout layout;
		layout.legacyNameOffset = version == EngineVersion::UE4_22 ? 0xC : 0x10;

		if (casePreservingName)
		{
			layout.entryHeaderOffset = 4;
			layout.lengthShift = 1;
			layout.entryStride = 4;
		}

		return layout;
	}
};
