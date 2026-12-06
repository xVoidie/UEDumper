#pragma once

#include <RmlUi/Core/DataModelHandle.h>

namespace Rml
{
	class ElementDocument;
}

namespace LogWindow
{
	void Bind(Rml::DataModelConstructor& constructor);

	void ExportLog();

	void Update(Rml::DataModelHandle model);

	void ScrollToEnd(Rml::ElementDocument* document);

	void ResizeDock(Rml::DataModelHandle model, float mouseY);
}
