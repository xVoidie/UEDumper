#pragma once

#include "Core/Properties/Property.hpp"
#include "Core/Properties/FFieldClass.hpp"

class FieldPathProperty : public Property
{
public:
	using Property::Property;

	[[nodiscard]] FFieldClass PropertyClass() const { return FFieldClass(engine, ReadPointer(Offsets().fieldPathProperty.propertyClass)); }
};
