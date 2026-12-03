#pragma once

#include <RmlUi/Core/DataModelHandle.h>

namespace LiveWindow
{
	void bind(Rml::DataModelConstructor& constructor);

	void update(Rml::DataModelHandle model);

	void refresh();

	void toggleGuessClass();
}
