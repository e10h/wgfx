#pragma once

#include "texture.h"
#include "staging.h"
#include <vector>

namespace wgfx
{
	struct Uniform
	{
		bool isDepth = false;

		Buffer buffer;
		BindGroupEntry entry = {};
		int binding = 0;
		int minBindingSize = 0;
		int offset = 0;
		int stride = 0;
		int quantity = 0;
		int maxQuantity = 0;

		Uniform() = default;
	};

	Uniform* createUniform(int i, size_t size, float data);
	Uniform* createUniform(int i, size_t size, const float* array);
	Uniform* createStorageBuffer(int i, size_t size, const void* data = nullptr);
	Uniform* createTexture(int i, Texture texture);
	Uniform* createSampler(int i, Texture texture);

	class Uniforms
	{
	public:
		std::vector<Uniform*> uniforms;
		int dynamicUniformCount = 0;
		std::vector<uint32_t> dynamicOffsets;

		std::vector<BindGroupLayoutEntry> layouts;
		std::vector<BindGroupEntry> entries;

		BindGroup bindGroup;
		BindGroupLayout bindGroupLayout;
		BindGroupLayoutDescriptor bindGroupLayoutDesc = {};
		bool bindGroupDirty = true;
		bool bindGroupLayoutDirty = true;

		static size_t nextPow2(size_t v)
		{
			size_t p = 256;
			constexpr size_t kMaxPow2 = size_t(1) << (sizeof(size_t) * 8 - 2);
			while (p < v && p < kMaxPow2)
				p <<= 1;
			return p;
		}

		void clear()
		{
			for (auto* uniform : uniforms)
				uniform->quantity = 0;
		}

		void touch()
		{
			if (bindGroupLayoutDirty || !bindGroupLayout)
			{
				bindGroupLayoutDesc.entryCount = layouts.size();
				bindGroupLayoutDesc.entries = layouts.data();
				bindGroupLayout = device.CreateBindGroupLayout(&bindGroupLayoutDesc);
				bindGroupLayoutDirty = false;
				bindGroupDirty = true;
			}

			if (bindGroupDirty || !bindGroup)
			{
				BindGroupDescriptor bindGroupDesc = {};
				bindGroupDesc.layout = bindGroupLayout;
				bindGroupDesc.entryCount = entries.size();
				bindGroupDesc.entries = entries.data();
				bindGroup = device.CreateBindGroup(&bindGroupDesc);
				bindGroupDirty = false;
			}
		}

		void updateUniform(Uniform* uniform, const float* array)
		{
			Uniform* current = uniforms.at(uniform->binding);
			if (current->maxQuantity > 0 && current->quantity >= current->maxQuantity)
				current->quantity = 0;

			int dynamicOffset = current->quantity * current->stride;
			if (dynamicOffsets.size() <= static_cast<size_t>(uniform->binding))
				dynamicOffsets.resize(uniform->binding + 1, 0);
			dynamicOffsets.at(uniform->binding) = dynamicOffset;

			queue.WriteBuffer(current->buffer, dynamicOffset, array, uniform->minBindingSize);
			current->quantity++;
		}

		void setUniform(Uniform* uniform)
		{
			BindGroupLayoutEntry layout = {};
			layout.binding = uniform->binding;
			layout.visibility = ShaderStage::Vertex | ShaderStage::Fragment | ShaderStage::Compute;
			layout.buffer.type = BufferBindingType::Uniform;
			layout.buffer.minBindingSize = uniform->minBindingSize;
			layout.buffer.hasDynamicOffset = true;
			dynamicUniformCount++;
			dynamicOffsets.push_back(0);
			uniforms.push_back(uniform);
			layouts.push_back(layout);
			entries.push_back(uniform->entry);
			bindGroupLayoutDirty = true;
			bindGroupDirty = true;
		}

		void setTexture(Uniform* uniform)
		{
			BindGroupLayoutEntry layout = {};
			layout.binding = uniform->binding;
			layout.visibility = ShaderStage::Fragment;
			layout.texture.sampleType = uniform->isDepth ? TextureSampleType::Depth : TextureSampleType::Float;
			layout.texture.viewDimension = TextureViewDimension::e2D;
			uniforms.push_back(uniform);
			layouts.push_back(layout);
			entries.push_back(uniform->entry);
			bindGroupLayoutDirty = true;
			bindGroupDirty = true;
		}

		void setTextureArray(Uniform* uniform)
		{
			BindGroupLayoutEntry layout = {};
			layout.binding = uniform->binding;
			layout.visibility = ShaderStage::Fragment;
			layout.texture.sampleType = TextureSampleType::Float;
			layout.texture.viewDimension = TextureViewDimension::e2DArray;
			uniforms.push_back(uniform);
			layouts.push_back(layout);
			entries.push_back(uniform->entry);
			bindGroupLayoutDirty = true;
			bindGroupDirty = true;
		}

		void setSampler(Uniform* uniform)
		{
			BindGroupLayoutEntry layout = {};
			layout.binding = uniform->binding;
			layout.visibility = ShaderStage::Fragment;
			layout.sampler.type = SamplerBindingType::Filtering;
			uniforms.push_back(uniform);
			layouts.push_back(layout);
			entries.push_back(uniform->entry);
			bindGroupLayoutDirty = true;
			bindGroupDirty = true;
		}

		void setStorageBuffer(Uniform* uniform)
		{
			BindGroupLayoutEntry layout = {};
			layout.binding = uniform->binding;
			layout.visibility = ShaderStage::Fragment | ShaderStage::Compute;
			layout.buffer.type = BufferBindingType::ReadOnlyStorage;
			layout.buffer.minBindingSize = 0;
			layout.buffer.hasDynamicOffset = false;
			uniforms.push_back(uniform);
			layouts.push_back(layout);
			entries.push_back(uniform->entry);
			bindGroupLayoutDirty = true;
			bindGroupDirty = true;
		}

		void setStorageBufferRW(Uniform* uniform)
		{
			BindGroupLayoutEntry layout = {};
			layout.binding = uniform->binding;
			layout.visibility = ShaderStage::Fragment | ShaderStage::Compute;
			layout.buffer.type = BufferBindingType::Storage;
			layout.buffer.minBindingSize = 0;
			layout.buffer.hasDynamicOffset = false;
			uniforms.push_back(uniform);
			layouts.push_back(layout);
			entries.push_back(uniform->entry);
			bindGroupLayoutDirty = true;
			bindGroupDirty = true;
		}

		void updateStorageBuffer(Uniform* uniform, const void* data, size_t size, size_t offset = 0)
		{
			if (size == 0 || data == nullptr)
				return;

			const size_t alignedSize = (size + 3) & ~size_t(3);
			const size_t requiredSize = offset + alignedSize;

			if (!uniform->buffer || requiredSize > uniform->buffer.GetSize())
			{
				const size_t newCapacity = nextPow2(requiredSize);
				if (uniform->buffer)
				{
					stagingRing.discardDestination(uniform->buffer);
					uniform->buffer.Destroy();
				}

				BufferDescriptor desc = {};
				desc.size = newCapacity;
				desc.usage = BufferUsage::CopyDst | BufferUsage::Storage;
				desc.mappedAtCreation = false;
				uniform->buffer = device.CreateBuffer(&desc);

				uniform->entry.buffer = uniform->buffer;
				uniform->entry.offset = 0;
				uniform->entry.size = newCapacity;

				for (auto& entry : entries)
				{
					if (entry.binding == static_cast<uint32_t>(uniform->binding))
					{
						entry.buffer = uniform->buffer;
						entry.offset = 0;
						entry.size = newCapacity;
						break;
					}
				}

				bindGroupDirty = true;
				if (bindGroupLayout)
				{
					BindGroupDescriptor bindGroupDesc = {};
					bindGroupDesc.layout = bindGroupLayout;
					bindGroupDesc.entryCount = entries.size();
					bindGroupDesc.entries = entries.data();
					bindGroup = device.CreateBindGroup(&bindGroupDesc);
					bindGroupDirty = false;
				}
			}

			stagingRing.upload(uniform->buffer, offset, data, size);
		}
	};
}
