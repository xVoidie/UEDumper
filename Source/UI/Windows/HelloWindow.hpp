#pragma once

#include <RmlUi/Core/DataModelHandle.h>

#include <cstdint>
#include <string>

namespace HelloWindow
{
	void bind(Rml::DataModelConstructor& constructor);

	void update(Rml::DataModelHandle model);

	void useProcess(const std::string& processName, uint32_t processId);
}
