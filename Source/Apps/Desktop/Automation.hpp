#pragma once

#include <RmlUi/Core/DataModelHandle.h>

namespace Automation
{
	void Bind(Rml::DataModelConstructor& constructor);

	void Initialize();

	void Update(Rml::DataModelHandle model);

	void Shutdown();
}
