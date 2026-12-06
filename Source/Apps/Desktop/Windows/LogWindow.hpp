#pragma once

#include <RmlUi/Core/DataModelHandle.h>

namespace LogWindow
{
	void Bind(Rml::DataModelConstructor& constructor);

	void ExportLog();

	void Update(Rml::DataModelHandle model);

	void ResizeDock(Rml::DataModelHandle model, float mouseY);
}
