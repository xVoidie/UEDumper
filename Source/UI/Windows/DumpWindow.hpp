#pragma once

#include <RmlUi/Core/DataModelHandle.h>

namespace DumpWindow
{
	void bind(Rml::DataModelConstructor& constructor);

	void update();

	void start();

	void fail();
}
