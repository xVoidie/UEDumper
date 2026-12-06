#include "Core/Properties/FField.hpp"

FFieldClass FField::Class() const
{
	if (!*this)
		return {};

	return FFieldClass(engine, engine->GetProcess().Read<uint64_t>(address + engine->Offsets().ffield.classPrivate));
}

FField FField::Next() const
{
	if (!*this)
		return {};

	return FField(engine, engine->GetProcess().Read<uint64_t>(address + engine->Offsets().ffield.next));
}

uint64_t FField::Owner() const
{
	if (!*this)
		return 0;

	return engine->GetProcess().Read<uint64_t>(address + engine->Offsets().ffield.owner);
}

uint32_t FField::Flags() const
{
	if (!*this)
		return 0;

	return engine->GetProcess().Read<uint32_t>(address + engine->Offsets().ffield.flagsPrivate);
}

FName FField::Name() const
{
	if (!*this)
		return {};

	return engine->ReadName(address + engine->Offsets().ffield.namePrivate);
}

std::string FField::NameString() const
{
	if (!*this)
		return "None";

	return engine->Names().ToString(Name());
}
