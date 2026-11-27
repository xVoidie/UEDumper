#pragma once

#include <imgui.h>

#include <string>

namespace Textures
{
	void createDefaultTextures();

	ImTextureID get(const std::string& description);
}
