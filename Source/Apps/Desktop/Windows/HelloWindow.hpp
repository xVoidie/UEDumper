#pragma once

#include <RmlUi/Core/DataModelHandle.h>

#include <cstdint>

namespace HelloWindow
{
	void bind(Rml::DataModelConstructor& constructor);

	void update(Rml::DataModelHandle model);

	void attachProcess(uint32_t processId);
}
