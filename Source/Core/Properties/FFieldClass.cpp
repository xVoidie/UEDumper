#include "Core/Properties/FFieldClass.hpp"

FName FFieldClass::Name() const
{
	if (!*this)
		return {};

	return engine->ReadName(address + engine->Offsets().fieldClass.name);
}

std::string FFieldClass::NameString() const
{
	if (!*this)
		return "None";

	return engine->Names().ToString(Name());
}

uint64_t FFieldClass::Id() const
{
	if (!*this)
		return 0;

	return engine->GetProcess().Read<uint64_t>(address + engine->Offsets().fieldClass.id);
}

uint64_t FFieldClass::CastFlags() const
{
	if (!*this)
		return 0;

	return engine->GetProcess().Read<uint64_t>(address + engine->Offsets().fieldClass.castFlags);
}

FFieldClass FFieldClass::SuperClass() const
{
	if (!*this)
		return {};

	return FFieldClass(engine, engine->GetProcess().Read<uint64_t>(address + engine->Offsets().fieldClass.superClass));
}
