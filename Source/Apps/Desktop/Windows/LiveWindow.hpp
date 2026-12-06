#pragma once

#include <RmlUi/Core/DataModelHandle.h>

namespace LiveWindow
{
	void Bind(Rml::DataModelConstructor& constructor);

	void Update(Rml::DataModelHandle model);

	void Refresh();

	void ToggleGuessClass();
}
