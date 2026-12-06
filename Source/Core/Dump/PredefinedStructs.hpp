#pragma once

#include "Core/Layout/MemberOffsets.hpp"
#include "Core/Reflection/Database.hpp"

void RegisterPredefinedStructs(Reflection::Database& database, const MemberOffsets& offsets, bool usesLowercaseStruct);
