#include "UI/Textures.hpp"

#include "Common/Logger.hpp"
#include "UI/Assets/LogoImage.hpp"
#include "UI/Assets/WarningImage.hpp"
#include "UI/Platform/Window.hpp"

#include <unordered_map>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include <stb/stb_image.h>

namespace
{
	std::unordered_map<std::string, ImTextureID> textures;

	void createTexture(const unsigned char* imageData, const int size, const std::string& description, const bool useAsWindowIcon)
	{
		int width = 0;
		int height = 0;
		int channels = 0;

		unsigned char* pixels = stbi_load_from_memory(imageData, size, &width, &height, &channels, 4);
		if (!pixels)
		{
			Logger::log(LogLevel::Error, "TEXTURES", "Could not decode texture %s: %s", description.c_str(), stbi_failure_reason());
			return;
		}

		textures[description] = Window::createTexture(pixels, width, height);

		if (useAsWindowIcon)
			Window::setIcon(pixels, width, height);

		stbi_image_free(pixels);
	}
}

void Textures::createDefaultTextures()
{
	createTexture(warningLogoData, sizeof(warningLogoData), "warninglogo", false);
	createTexture(logoData, sizeof(logoData), "logo", true);
}

ImTextureID Textures::get(const std::string& description)
{
	const auto texture = textures.find(description);

	return texture == textures.end() ? ImTextureID_Invalid : texture->second;
}
