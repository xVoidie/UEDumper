#pragma once

#include "Core/Properties/Property.hpp"

class BoolProperty : public Property
{
public:
	using Property::Property;

	[[nodiscard]] uint8_t FieldSize() const { return ReadMember<uint8_t>(Offsets().boolProperty.fieldSize); }

	[[nodiscard]] uint8_t ByteOffset() const { return ReadMember<uint8_t>(Offsets().boolProperty.byteOffset); }

	[[nodiscard]] uint8_t ByteMask() const { return ReadMember<uint8_t>(Offsets().boolProperty.byteMask); }

	[[nodiscard]] uint8_t FieldMask() const { return ReadMember<uint8_t>(Offsets().boolProperty.fieldMask); }
};
