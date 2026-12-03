#pragma once

#include <RmlUi/Core/DataModelHandle.h>

namespace MenuBar
{
	void bind(Rml::DataModelConstructor& constructor);

	void closeMenu(Rml::DataModelHandle model);
}
