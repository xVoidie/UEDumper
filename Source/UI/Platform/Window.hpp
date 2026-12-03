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
	bool create(const char* title, int width, int height);

	void shutdown();

	Rml::SystemInterface* getSystemInterface();

	Rml::RenderInterface* getRenderInterface();

	Rml::Vector2i getSize();

	float getDisplayScale();

	std::filesystem::path getResourceDirectory();

	bool processEvents(Rml::Context* context);

	void beginFrame();

	void presentFrame();
}
