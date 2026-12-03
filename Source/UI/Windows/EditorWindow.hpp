#pragma once

#include <RmlUi/Core/DataModelHandle.h>

#include <string>

namespace EditorWindow
{
	void bind(Rml::DataModelConstructor& constructor);

	void update(Rml::DataModelHandle model);

	void reset();

	void openObject(const std::string& name);

	void stepHistory(int direction);

	bool closePackageMenu();
}
