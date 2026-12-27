#pragma once

#include <filesystem>
#include <fstream>
#include <vector>

#include "context.h"

namespace wgfx
{
	struct Texture
	{
		TextureView textureView;
		Sampler sampler;

		Texture() = default;
	};

	Texture loadTexture(const std::filesystem::path& path);
	Texture loadTextureAtlas(const std::filesystem::path& path);
	Texture loadTextureArray(const std::vector<std::filesystem::path>& paths);
	wgpu::Texture makeTexture(const std::filesystem::path& path, Device device, TextureView* pTextureView);
	Texture loadTexture(TextureView& texture);

}