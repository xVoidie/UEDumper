#pragma once

#include "Core/Layout/RecordBuilder.hpp"

struct EnumOffsets
{
	int cppType = -1;
	int names = -1;
	int cppForm = -1;
	int namesSize = 0;
	RecordSize record;
};
