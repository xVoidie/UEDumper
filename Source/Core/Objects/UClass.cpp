#include "Core/Objects/UClass.hpp"

uint32_t UClass::ClassFlags() const
{
	return ReadMember<uint32_t>(engine->Offsets().classOffsets.classFlags);
}

uint64_t UClass::CastFlags() const
{
	return ReadMember<uint64_t>(engine->Offsets().classOffsets.classCastFlags);
}

UClass UClass::ClassWithin() const
{
	return UClass(engine, ReadPointer(engine->Offsets().classOffsets.classWithin));
}

UObject UClass::DefaultObject() const
{
	return UObject(engine, ReadPointer(engine->Offsets().classOffsets.classDefaultObject));
}
