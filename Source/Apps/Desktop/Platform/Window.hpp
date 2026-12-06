#pragma once

#include <RmlUi/Core/Types.h>

#include <filesystem>

namespace Rml
{
	class Context;
	class RenderInterface;
	class SystemInterface;
}

namespace Window
{
	bool Create(const char* title, int width, int height);

	void Shutdown();

	Rml::SystemInterface* GetSystemInterface();

	Rml::RenderInterface* GetRenderInterface();

	Rml::Vector2i GetSize();

	float GetDisplayScale();

	std::filesystem::path GetBaseDirectory();

	std::filesystem::path GetResourceDirectory();

	void Wake();

	bool ProcessEvents(Rml::Context* context);

	void BeginFrame();

	void PresentFrame();
}
