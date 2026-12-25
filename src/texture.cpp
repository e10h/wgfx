#include "texture.h"

#include <algorithm>
#include <cstring>
#include <iostream>
#define STB_IMAGE_IMPLEMENTATION
#include <stb_image.h>

namespace wgfx
{
	static void writeMipMaps(Device dev, wgpu::Texture texture, Extent3D textureSize, uint32_t mipLevelCount, const unsigned char* pixelData)
	{
		Queue q = dev.GetQueue();

		TexelCopyTextureInfo destination = {};
		destination.texture = texture;
		destination.origin = { 0, 0, 0 };
		destination.aspect = TextureAspect::All;

		TexelCopyBufferLayout source = {};
		source.offset = 0;

		Extent3D mipLevelSize = textureSize;
		std::vector<unsigned char> previousLevelPixels;
		Extent3D previousMipLevelSize = {};
		for (uint32_t level = 0; level < mipLevelCount; ++level)
		{
			std::vector<unsigned char> pixels(4 * mipLevelSize.width * mipLevelSize.height);
			if (level == 0)
			{
				std::memcpy(pixels.data(), pixelData, pixels.size());
			}
			else
			{
				for (uint32_t i = 0; i < mipLevelSize.width; ++i)
				{
					for (uint32_t j = 0; j < mipLevelSize.height; ++j)
					{
						unsigned char* p = &pixels[4 * (j * mipLevelSize.width + i)];
						unsigned char* p00 = &previousLevelPixels[4 * ((2 * j + 0) * previousMipLevelSize.width + (2 * i + 0))];
						unsigned char* p01 = &previousLevelPixels[4 * ((2 * j + 0) * previousMipLevelSize.width + (2 * i + 1))];
						unsigned char* p10 = &previousLevelPixels[4 * ((2 * j + 1) * previousMipLevelSize.width + (2 * i + 0))];
						unsigned char* p11 = &previousLevelPixels[4 * ((2 * j + 1) * previousMipLevelSize.width + (2 * i + 1))];
						p[0] = (p00[0] + p01[0] + p10[0] + p11[0]) / 4;
						p[1] = (p00[1] + p01[1] + p10[1] + p11[1]) / 4;
						p[2] = (p00[2] + p01[2] + p10[2] + p11[2]) / 4;
						p[3] = (p00[3] + p01[3] + p10[3] + p11[3]) / 4;
					}
				}
			}

			destination.mipLevel = level;
			source.bytesPerRow = 4 * mipLevelSize.width;
			source.rowsPerImage = mipLevelSize.height;
			q.WriteTexture(&destination, pixels.data(), pixels.size(), &source, &mipLevelSize);

			previousLevelPixels = std::move(pixels);
			previousMipLevelSize = mipLevelSize;
			mipLevelSize.width /= 2;
			mipLevelSize.height /= 2;
		}
	}

	static uint32_t bit_width(uint32_t m)
	{
		if (m == 0) return 0;
		uint32_t w = 0;
		while (m >>= 1) ++w;
		return w;
	}

	Texture loadTexture(const std::filesystem::path& path)
	{
		Texture texture;

		SamplerDescriptor samplerDesc = {};
		samplerDesc.addressModeU = AddressMode::Repeat;
		samplerDesc.addressModeV = AddressMode::Repeat;
		samplerDesc.addressModeW = AddressMode::Repeat;
		samplerDesc.magFilter = FilterMode::Nearest;
		samplerDesc.minFilter = FilterMode::Nearest;
		samplerDesc.mipmapFilter = MipmapFilterMode::Linear;
		samplerDesc.lodMinClamp = 0.0f;
		samplerDesc.lodMaxClamp = 8.0f;
		samplerDesc.compare = CompareFunction::Undefined;
		samplerDesc.maxAnisotropy = 1;
		texture.sampler = device.CreateSampler(&samplerDesc);

		texture.textureView = nullptr;
		wgpu::Texture tex = makeTexture(path, device, &texture.textureView);
		if (!texture.textureView)
			std::cerr << "Could not load texture!\n";
		return texture;
	}

	Texture loadTextureAtlas(const std::filesystem::path& path)
	{
		Texture texture;

		SamplerDescriptor samplerDesc = {};
		samplerDesc.addressModeU = AddressMode::ClampToEdge;
		samplerDesc.addressModeV = AddressMode::ClampToEdge;
		samplerDesc.addressModeW = AddressMode::ClampToEdge;
		samplerDesc.magFilter = FilterMode::Nearest;
		samplerDesc.minFilter = FilterMode::Nearest;
		samplerDesc.mipmapFilter = MipmapFilterMode::Nearest;
		samplerDesc.lodMinClamp = 0.0f;
		samplerDesc.lodMaxClamp = 0.0f;
		samplerDesc.compare = CompareFunction::Undefined;
		samplerDesc.maxAnisotropy = 1;
		texture.sampler = device.CreateSampler(&samplerDesc);

		int w, h, channels;
		unsigned char* pixelData = stbi_load(path.string().c_str(), &w, &h, &channels, 4);
		if (!pixelData)
		{
			std::cerr << "Could not load atlas texture!\n";
			return texture;
		}

		TextureDescriptor textureDesc = {};
		textureDesc.dimension = TextureDimension::e2D;
		textureDesc.format = TextureFormat::RGBA8Unorm;
		textureDesc.size = { static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1 };
		textureDesc.mipLevelCount = 1;
		textureDesc.sampleCount = 1;
		textureDesc.usage = TextureUsage::TextureBinding | TextureUsage::CopyDst;
		wgpu::Texture tex = device.CreateTexture(&textureDesc);

		TexelCopyTextureInfo destination = {};
		destination.texture = tex;
		destination.origin = { 0, 0, 0 };
		destination.aspect = TextureAspect::All;
		destination.mipLevel = 0;

		TexelCopyBufferLayout source = {};
		source.offset = 0;
		source.bytesPerRow = 4 * w;
		source.rowsPerImage = h;

		Extent3D writeSize = { static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1 };
		queue.WriteTexture(&destination, pixelData, 4 * w * h, &source, &writeSize);
		stbi_image_free(pixelData);

		TextureViewDescriptor textureViewDesc = {};
		textureViewDesc.aspect = TextureAspect::All;
		textureViewDesc.baseArrayLayer = 0;
		textureViewDesc.arrayLayerCount = 1;
		textureViewDesc.baseMipLevel = 0;
		textureViewDesc.mipLevelCount = 1;
		textureViewDesc.dimension = TextureViewDimension::e2D;
		textureViewDesc.format = textureDesc.format;
		texture.textureView = tex.CreateView(&textureViewDesc);
		return texture;
	}

	Texture loadTextureArray(const std::vector<std::filesystem::path>& paths)
	{
		Texture texture;
		if (paths.empty())
		{
			std::cerr << "No texture paths provided for texture array!" << std::endl;
			return texture;
		}

		int w, h, channels;
		unsigned char* firstPixelData = stbi_load(paths[0].string().c_str(), &w, &h, &channels, 4);
		if (!firstPixelData)
		{
			std::cerr << "Failed to load first texture: " << paths[0] << std::endl;
			return texture;
		}

		SamplerDescriptor samplerDesc = {};
		samplerDesc.addressModeU = AddressMode::Repeat;
		samplerDesc.addressModeV = AddressMode::Repeat;
		samplerDesc.addressModeW = AddressMode::Repeat;
		samplerDesc.magFilter = FilterMode::Nearest;
		samplerDesc.minFilter = FilterMode::Nearest;
		samplerDesc.mipmapFilter = MipmapFilterMode::Linear;
		samplerDesc.lodMinClamp = 0.0f;
		samplerDesc.lodMaxClamp = 8.0f;
		samplerDesc.compare = CompareFunction::Undefined;
		samplerDesc.maxAnisotropy = 1;
		texture.sampler = device.CreateSampler(&samplerDesc);

		TextureDescriptor textureDesc = {};
		textureDesc.dimension = TextureDimension::e2D;
		textureDesc.format = TextureFormat::RGBA8Unorm;
		textureDesc.size = { static_cast<uint32_t>(w), static_cast<uint32_t>(h), static_cast<uint32_t>(paths.size()) };
		textureDesc.mipLevelCount = bit_width(std::max(textureDesc.size.width, textureDesc.size.height));
		textureDesc.sampleCount = 1;
		textureDesc.usage = TextureUsage::TextureBinding | TextureUsage::CopyDst;
		wgpu::Texture wgpuTexture = device.CreateTexture(&textureDesc);

		Queue q = device.GetQueue();
		for (size_t i = 0; i < paths.size(); ++i)
		{
			unsigned char* pixelData = nullptr;
			if (i == 0)
			{
				pixelData = firstPixelData;
			}
			else
			{
				int lw, lh, lc;
				pixelData = stbi_load(paths[i].string().c_str(), &lw, &lh, &lc, 4);
				if (!pixelData) continue;
				if (lw != w || lh != h)
				{
					stbi_image_free(pixelData);
					continue;
				}
			}

			TexelCopyTextureInfo destination = {};
			destination.texture = wgpuTexture;
			destination.origin = { 0, 0, static_cast<uint32_t>(i) };
			destination.aspect = TextureAspect::All;

			TexelCopyBufferLayout source = {};
			source.offset = 0;

			Extent3D mipLevelSize = { static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1 };
			std::vector<unsigned char> previousLevelPixels;
			Extent3D previousMipLevelSize = {};

			for (uint32_t level = 0; level < textureDesc.mipLevelCount; ++level)
			{
				std::vector<unsigned char> pixels(4 * mipLevelSize.width * mipLevelSize.height);
				if (level == 0)
				{
					std::memcpy(pixels.data(), pixelData, pixels.size());
				}
				else
				{
					for (uint32_t x = 0; x < mipLevelSize.width; ++x)
					{
						for (uint32_t y = 0; y < mipLevelSize.height; ++y)
						{
							unsigned char* p = &pixels[4 * (y * mipLevelSize.width + x)];
							unsigned char* p00 = &previousLevelPixels[4 * ((2 * y + 0) * previousMipLevelSize.width + (2 * x + 0))];
							unsigned char* p01 = &previousLevelPixels[4 * ((2 * y + 0) * previousMipLevelSize.width + (2 * x + 1))];
							unsigned char* p10 = &previousLevelPixels[4 * ((2 * y + 1) * previousMipLevelSize.width + (2 * x + 0))];
							unsigned char* p11 = &previousLevelPixels[4 * ((2 * y + 1) * previousMipLevelSize.width + (2 * x + 1))];
							p[0] = (p00[0] + p01[0] + p10[0] + p11[0]) / 4;
							p[1] = (p00[1] + p01[1] + p10[1] + p11[1]) / 4;
							p[2] = (p00[2] + p01[2] + p10[2] + p11[2]) / 4;
							p[3] = (p00[3] + p01[3] + p10[3] + p11[3]) / 4;
						}
					}
				}

				destination.mipLevel = level;
				source.bytesPerRow = 4 * mipLevelSize.width;
				source.rowsPerImage = mipLevelSize.height;
				q.WriteTexture(&destination, pixels.data(), pixels.size(), &source, &mipLevelSize);

				previousLevelPixels = std::move(pixels);
				previousMipLevelSize = mipLevelSize;
				mipLevelSize.width /= 2;
				mipLevelSize.height /= 2;
			}

			if (i > 0)
				stbi_image_free(pixelData);
		}
		stbi_image_free(firstPixelData);

		TextureViewDescriptor textureViewDesc = {};
		textureViewDesc.aspect = TextureAspect::All;
		textureViewDesc.baseArrayLayer = 0;
		textureViewDesc.arrayLayerCount = static_cast<uint32_t>(paths.size());
		textureViewDesc.baseMipLevel = 0;
		textureViewDesc.mipLevelCount = textureDesc.mipLevelCount;
		textureViewDesc.dimension = TextureViewDimension::e2DArray;
		textureViewDesc.format = textureDesc.format;
		texture.textureView = wgpuTexture.CreateView(&textureViewDesc);
		return texture;
	}

	wgpu::Texture makeTexture(const std::filesystem::path& path, Device dev, TextureView* pTextureView)
	{
		int w, h, channels;
		unsigned char* pixelData = stbi_load(path.string().c_str(), &w, &h, &channels, 4);
		if (nullptr == pixelData) return nullptr;

		TextureDescriptor textureDesc = {};
		textureDesc.dimension = TextureDimension::e2D;
		textureDesc.format = TextureFormat::RGBA8Unorm;
		textureDesc.size = { static_cast<uint32_t>(w), static_cast<uint32_t>(h), 1 };
		textureDesc.mipLevelCount = bit_width(std::max(textureDesc.size.width, textureDesc.size.height));
		textureDesc.sampleCount = 1;
		textureDesc.usage = TextureUsage::TextureBinding | TextureUsage::CopyDst;
		wgpu::Texture texture = dev.CreateTexture(&textureDesc);

		writeMipMaps(dev, texture, textureDesc.size, textureDesc.mipLevelCount, pixelData);
		stbi_image_free(pixelData);

		if (pTextureView)
		{
			TextureViewDescriptor textureViewDesc = {};
			textureViewDesc.aspect = TextureAspect::All;
			textureViewDesc.baseArrayLayer = 0;
			textureViewDesc.arrayLayerCount = 1;
			textureViewDesc.baseMipLevel = 0;
			textureViewDesc.mipLevelCount = textureDesc.mipLevelCount;
			textureViewDesc.dimension = TextureViewDimension::e2D;
			textureViewDesc.format = textureDesc.format;
			*pTextureView = texture.CreateView(&textureViewDesc);
		}
		return texture;
	}

	Texture loadTexture(wgpu::TextureView& textureView)
	{
		Texture texture;

		SamplerDescriptor samplerDesc = {};
		samplerDesc.addressModeU = AddressMode::Repeat;
		samplerDesc.addressModeV = AddressMode::Repeat;
		samplerDesc.addressModeW = AddressMode::Repeat;
		samplerDesc.magFilter = FilterMode::Nearest;
		samplerDesc.minFilter = FilterMode::Nearest;
		samplerDesc.mipmapFilter = MipmapFilterMode::Linear;
		samplerDesc.lodMinClamp = 0.0f;
		samplerDesc.lodMaxClamp = 8.0f;
		samplerDesc.compare = CompareFunction::Undefined;
		samplerDesc.maxAnisotropy = 1;
		texture.sampler = device.CreateSampler(&samplerDesc);
		texture.textureView = textureView;
		return texture;
	}
}
