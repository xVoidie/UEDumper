#pragma once

#include <imgui.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace Window
{
	using FileDialogCallback = std::function<void(const std::optional<std::filesystem::path>& path)>;

	bool create(const char* title, int width, int height);

	void pollEvents(bool& done);

	void beginFrame();

	void endFrame(bool vsync = true);

	void shutdown();

	ImVec2 getSize();

	ImTextureID createTexture(const uint8_t* rgbaPixels, int width, int height);

	void setIcon(const uint8_t* rgbaPixels, int width, int height);

	void openUrl(const std::string& url);

	void openFileDialog(const char* filterName, const char* extension, FileDialogCallback onClosed);
}
