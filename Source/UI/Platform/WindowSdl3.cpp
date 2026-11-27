#include "UI/Platform/Window.hpp"

#include "Common/Logger.hpp"
#include "UI/Theme.hpp"

#include <imgui_impl_opengl3.h>
#include <imgui_impl_sdl3.h>

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>

namespace
{
	SDL_Window* window = nullptr;
	SDL_GLContext glContext = nullptr;
	int currentSwapInterval = -1;

	struct DialogRequest
	{
		Window::FileDialogCallback onClosed;
		SDL_DialogFileFilter filter{};
		std::string filterName;
		std::string pattern;
	};

	void dialogClosed(void* userData, const char* const* fileList, int)
	{
		const auto* request = static_cast<DialogRequest*>(userData);

		if (fileList && fileList[0])
			request->onClosed(std::filesystem::path(fileList[0]));
		else
			request->onClosed(std::nullopt);

		delete request;
	}
}

bool Window::create(const char* title, const int width, const int height)
{
	SDL_SetAppMetadata("UEDumper", "2.0.0", "com.spuckwaffel.uedumper");

	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		Logger::log(LogLevel::Error, "WINDOW", "SDL_Init failed: %s", SDL_GetError());
		return false;
	}

	SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
	SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
	SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
	SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
	SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);

	window = SDL_CreateWindow(title, width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
	if (!window)
	{
		Logger::log(LogLevel::Error, "WINDOW", "SDL_CreateWindow failed: %s", SDL_GetError());
		return false;
	}

	glContext = SDL_GL_CreateContext(window);
	if (!glContext)
	{
		Logger::log(LogLevel::Error, "WINDOW", "SDL_GL_CreateContext failed: %s", SDL_GetError());
		return false;
	}

	SDL_GL_MakeCurrent(window, glContext);
	SDL_ShowWindow(window);

	Logger::log(LogLevel::Debug, "WINDOW", "Using SDL video driver %s", SDL_GetCurrentVideoDriver());

	IMGUI_CHECKVERSION();
	ImGui::CreateContext();
	Theme::initialize();

	ImGui_ImplSDL3_InitForOpenGL(window, glContext);
	ImGui_ImplOpenGL3_Init("#version 130");

	return true;
}

void Window::pollEvents(bool& done)
{
	SDL_Event event;

	while (SDL_PollEvent(&event))
	{
		ImGui_ImplSDL3_ProcessEvent(&event);

		if (event.type == SDL_EVENT_QUIT)
			done = true;

		if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED && event.window.windowID == SDL_GetWindowID(window))
			done = true;
	}
}

void Window::beginFrame()
{
	ImGui_ImplOpenGL3_NewFrame();
	ImGui_ImplSDL3_NewFrame();
	ImGui::NewFrame();
}

void Window::endFrame(const bool vsync)
{
	ImGui::Render();

	const int swapInterval = vsync ? 1 : 0;

	if (swapInterval != currentSwapInterval)
	{
		SDL_GL_SetSwapInterval(swapInterval);
		currentSwapInterval = swapInterval;
	}

	const ImGuiIO& io = ImGui::GetIO();
	glViewport(0, 0, static_cast<int>(io.DisplaySize.x * io.DisplayFramebufferScale.x), static_cast<int>(io.DisplaySize.y * io.DisplayFramebufferScale.y));
	glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT);

	ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
	SDL_GL_SwapWindow(window);
}

void Window::shutdown()
{
	ImGui_ImplOpenGL3_Shutdown();
	ImGui_ImplSDL3_Shutdown();
	ImGui::DestroyContext();

	SDL_GL_DestroyContext(glContext);
	SDL_DestroyWindow(window);
	SDL_Quit();
}

ImVec2 Window::getSize()
{
	int width = 0;
	int height = 0;
	SDL_GetWindowSize(window, &width, &height);

	return ImVec2(static_cast<float>(width), static_cast<float>(height));
}

ImTextureID Window::createTexture(const uint8_t* rgbaPixels, const int width, const int height)
{
	GLuint texture = 0;
	glGenTextures(1, &texture);
	glBindTexture(GL_TEXTURE_2D, texture);

	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgbaPixels);

	return static_cast<ImTextureID>(texture);
}

void Window::setIcon(const uint8_t* rgbaPixels, const int width, const int height)
{
	SDL_Surface* surface = SDL_CreateSurfaceFrom(width, height, SDL_PIXELFORMAT_RGBA32, const_cast<uint8_t*>(rgbaPixels), width * 4);
	if (!surface)
		return;

	SDL_SetWindowIcon(window, surface);
	SDL_DestroySurface(surface);
}

void Window::openUrl(const std::string& url)
{
	if (!SDL_OpenURL(url.c_str()))
		Logger::log(LogLevel::Warning, "WINDOW", "Could not open %s: %s", url.c_str(), SDL_GetError());
}

void Window::openFileDialog(const char* filterName, const char* extension, FileDialogCallback onClosed)
{
	auto* request = new DialogRequest{ std::move(onClosed) };
	request->filterName = std::string(filterName) + " (*." + extension + ")";
	request->pattern = extension;
	request->filter = { request->filterName.c_str(), request->pattern.c_str() };

	SDL_ShowOpenFileDialog(dialogClosed, request, window, &request->filter, 1, nullptr, false);
}
