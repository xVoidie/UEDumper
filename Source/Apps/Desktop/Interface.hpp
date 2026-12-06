#pragma once

namespace Rml
{
	class Context;
}

namespace Interface
{
	bool Initialize();

	void Update();

	void Render();

	void Shutdown();

	Rml::Context* GetContext();
}
