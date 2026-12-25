#include "uniform.h"

namespace wgfx
{
	static uint32_t ceilToNextMultiple(uint32_t value, uint32_t step)
	{
		uint32_t divide_and_ceil = value / step + (value % step == 0 ? 0 : 1);
		return step * divide_and_ceil;
	}

	Uniform* createUniform(int i, size_t size, float data)
	{
		Uniform* uniform = new Uniform();
		uniform->binding = i;
		uniform->minBindingSize = static_cast<int>(size);
		uint32_t uniformStride = ceilToNextMultiple(
			static_cast<uint32_t>(size),
			static_cast<uint32_t>(deviceLimits.minUniformBufferOffsetAlignment));
		uniform->stride = static_cast<int>(uniformStride);
		uniform->maxQuantity = 2560;

		BufferDescriptor desc = {};
		desc.size = static_cast<uint64_t>(uniform->maxQuantity) * uniformStride + size;
		desc.usage = BufferUsage::CopyDst | BufferUsage::Uniform;
		desc.mappedAtCreation = false;
		uniform->buffer = device.CreateBuffer(&desc);

		queue.WriteBuffer(uniform->buffer, 0, &data, size);

		uniform->entry.binding = i;
		uniform->entry.buffer = uniform->buffer;
		uniform->entry.offset = 0;
		uniform->entry.size = size;
		return uniform;
	}

	Uniform* createUniform(int i, size_t size, const float* array)
	{
		Uniform* uniform = new Uniform();
		uniform->binding = i;
		uniform->minBindingSize = static_cast<int>(size);
		uint32_t uniformStride = ceilToNextMultiple(
			static_cast<uint32_t>(size),
			static_cast<uint32_t>(deviceLimits.minUniformBufferOffsetAlignment));
		uniform->stride = static_cast<int>(uniformStride);
		uniform->maxQuantity = 2560;

		BufferDescriptor desc = {};
		desc.size = static_cast<uint64_t>(uniform->maxQuantity) * uniformStride + size;
		desc.usage = BufferUsage::CopyDst | BufferUsage::Uniform;
		desc.mappedAtCreation = false;
		uniform->buffer = device.CreateBuffer(&desc);

		queue.WriteBuffer(uniform->buffer, 0, array, size);

		uniform->entry.binding = i;
		uniform->entry.buffer = uniform->buffer;
		uniform->entry.offset = 0;
		uniform->entry.size = size;
		return uniform;
	}

	Uniform* createStorageBuffer(int i, size_t size, const void* data)
	{
		Uniform* uniform = new Uniform();
		uniform->binding = i;

		size_t alignedSize = size < 4 ? 4 : ((size + 3) & ~size_t(3));
		uniform->minBindingSize = static_cast<int>(alignedSize);

		BufferDescriptor desc = {};
		desc.size = alignedSize;
		desc.usage = BufferUsage::CopyDst | BufferUsage::Storage;
		desc.mappedAtCreation = false;
		uniform->buffer = device.CreateBuffer(&desc);

		if (data != nullptr && size > 0)
			queue.WriteBuffer(uniform->buffer, 0, data, alignedSize);

		uniform->entry.binding = i;
		uniform->entry.buffer = uniform->buffer;
		uniform->entry.offset = 0;
		uniform->entry.size = alignedSize;
		return uniform;
	}

	Uniform* createTexture(int i, Texture texture)
	{
		Uniform* uniform = new Uniform();
		uniform->binding = i;
		uniform->entry.binding = i;
		uniform->entry.textureView = texture.textureView;
		return uniform;
	}

	Uniform* createSampler(int i, Texture texture)
	{
		Uniform* uniform = new Uniform();
		uniform->binding = i;
		uniform->entry.binding = i;
		uniform->entry.sampler = texture.sampler;
		return uniform;
	}
}
