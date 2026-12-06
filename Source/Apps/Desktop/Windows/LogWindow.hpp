#pragma once

#include <RmlUi/Core/DataModelHandle.h>

namespace Rml
{
	class ElementDocument;
}

namespace LogWindow
{
	void bind(Rml::DataModelConstructor& constructor);

	void exportLog();

	void update(Rml::DataModelHandle model);

	void scrollToEnd(Rml::ElementDocument* document);

	void resizeDock(Rml::DataModelHandle model, float mouseY);
}
