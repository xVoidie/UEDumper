#pragma once

#include <RmlUi/Core/DataModelHandle.h>
#include <RmlUi/Core/Input.h>

namespace Palette
{
	void bind(Rml::DataModelConstructor& constructor);

	void update(Rml::DataModelHandle model);

	void open();

	bool handleKey(Rml::Input::KeyIdentifier key);
}
