#pragma once

namespace Rml
{
	class Context;
}

namespace Interface
{
	bool initialize();

	void update();

	void render();

	void shutdown();

	Rml::Context* getContext();
}
