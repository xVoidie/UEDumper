#include "Core/Base/Logger.hpp"
#include "Apps/Desktop/Interface.hpp"
#include "Apps/Desktop/Platform/Window.hpp"

#include <SDL3/SDL_main.h>

int main(int, char**)
{
	Logger::Log(LogLevel::Info, "MAIN", "Starting UEDumper %s", UEDUMPER_VERSION);

	if (!Window::Create("UEDumper", 1280, 800))
		return 1;

	if (!Interface::Initialize())
	{
		Interface::Shutdown();
		Window::Shutdown();
		return 1;
	}

	bool running = true;

	while (running)
	{
		running = Window::ProcessEvents(Interface::GetContext());

		Interface::Update();

		Window::BeginFrame();
		Interface::Render();
		Window::PresentFrame();
	}

	Interface::Shutdown();
	Window::Shutdown();

	return 0;
}
