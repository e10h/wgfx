#include "buffer.h"
#include <cstring>

namespace wgfx
{
	VertexBuffer* createVertexBuffer(std::vector<float> vertices)
	{
		VertexBuffer* buffer = new VertexBuffer();
		buffer->data = vertices;

		BufferDescriptor desc = {};
		desc.size = vertices.size() * sizeof(float);
		desc.usage = BufferUsage::CopyDst | BufferUsage::Vertex;
		desc.mappedAtCreation = true;
		buffer->buffer = device.CreateBuffer(&desc);

		void* map = buffer->buffer.GetMappedRange(0, vertices.size() * sizeof(float));
		std::memcpy(map, vertices.data(), vertices.size() * sizeof(float));
		buffer->buffer.Unmap();

		return buffer;
	}

	void VertexBuffer::setAttribute(int location, VertexFormat type, int offset)
	{
		int typeOffset = 0;
		if (type == wgfx::vec1f)
			typeOffset = 1;
		else if (type == wgfx::vec2f)
			typeOffset = 2;
		else if (type == wgfx::vec3f)
			typeOffset = 3;

		VertexAttribute attrib = {};
		attrib.shaderLocation = location;
		attrib.format = type;
		attrib.offset = offset * sizeof(float);

		vertexAttribs.emplace_back(attrib);
		this->fields += typeOffset;
	}

	IndexBuffer* createIndexBuffer(std::vector<uint32_t> indices)
	{
		IndexBuffer* buffer = new IndexBuffer();
		buffer->data = indices;
		buffer->indexCount = static_cast<uint32_t>(indices.size());

		BufferDescriptor desc = {};
		desc.size = (indices.size() * sizeof(uint32_t) + 3) & ~size_t(3);
		desc.usage = BufferUsage::CopyDst | BufferUsage::Index;
		buffer->buffer = device.CreateBuffer(&desc);

		queue.WriteBuffer(buffer->buffer, 0, indices.data(), desc.size);

		return buffer;
	}
}
