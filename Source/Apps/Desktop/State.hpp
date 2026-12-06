#pragma once

#include <RmlUi/Core/DataModelHandle.h>

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace State
{
	inline Rml::String screen = "start";
	inline bool configured = true;
	inline bool offline = false;
	inline Rml::String dialog;
	inline Rml::String projectName;
	inline bool projectCreated = false;
	inline bool processFound = false;
	inline Rml::String processName;
	inline uint32_t processId = 0;

	void bind(Rml::DataModelConstructor& constructor);

	void setModel(Rml::DataModelHandle model);

	Rml::DataModelHandle model();

	void update();

	void dirty(const Rml::String& variableName);

	void setScreen(const Rml::String& screenName);

	void openDialog(const Rml::String& dialogName);

	void closeDialog();

	bool hasPackages();

	std::string projectFolder();

	void showToast(const Rml::String& message);

	void copyText(const Rml::String& text, const Rml::String& toastMessage);

	void runProcessing(
	    const Rml::String& title, const std::vector<std::string>& steps, std::function<void()> onDone = {});
}
