#include "Core/Objects/UClass.hpp"

uint64_t UClass::CastFlags() const
{
	return ReadMember<uint64_t>(engine->Offsets().classOffsets.classCastFlags);
}

UObject UClass::DefaultObject() const
{
	return UObject(engine, ReadPointer(engine->Offsets().classOffsets.classDefaultObject));
}
