#include "Core/Base/Logger.hpp"
#include "Apps/Desktop/Interface.hpp"
#include "Apps/Desktop/Platform/Window.hpp"

#include <SDL3/SDL_main.h>

int main(int, char**)
{
	Logger::log(LogLevel::Info, "MAIN", "Starting UEDumper %s", UEDUMPER_VERSION);

	if (!Window::create("UEDumper", 1280, 800))
		return 1;

	if (!Interface::initialize())
	{
		Interface::shutdown();
		Window::shutdown();
		return 1;
	}

	bool running = true;

	while (running)
	{
		running = Window::processEvents(Interface::getContext());

		Interface::update();

		Window::beginFrame();
		Interface::render();
		Window::presentFrame();
	}

	Interface::shutdown();
	Window::shutdown();

	return 0;
}
