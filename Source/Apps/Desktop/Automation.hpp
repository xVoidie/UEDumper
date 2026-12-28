#pragma once

#include <RmlUi/Core/DataModelHandle.h>

#include <string>

namespace Automation
{
	void Bind(Rml::DataModelConstructor& constructor);

	void Initialize();

	void Update(Rml::DataModelHandle model);

	void Shutdown();

	[[nodiscard]] std::string ServerAddress();

	bool EnableServer();
}
