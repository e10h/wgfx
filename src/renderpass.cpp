#include "renderpass.h"

namespace wgfx
{
	RenderPass::RenderPass()
	{
		clearValue = { 1.0, 0.0, 0.0, 0.0 };
		depth = nullptr;
	}

	void RenderPass::end()
	{
		if (renderPass)
		{
			renderPass.End();
			renderPass = nullptr;
			wgfx::renderPass = nullptr;
		}
	}

	void RenderPass::setClear(Color color)
	{
		clearValue = color;
	}

	void RenderPass::draw(Pipeline* pipeline)
	{
		renderPass.SetBindGroup(
			0,
			pipeline->uniforms.bindGroup,
			pipeline->uniforms.dynamicUniformCount,
			pipeline->uniforms.dynamicOffsets.data());
		renderPass.SetPipeline(pipeline->pipeline);
		renderPass.SetVertexBuffer(0, pipeline->vbos.current->buffer, 0, pipeline->vbos.current->buffer.GetSize());
		renderPass.SetIndexBuffer(pipeline->ibos.current->buffer, IndexFormat::Uint32, 0, pipeline->ibos.current->buffer.GetSize());
		renderPass.DrawIndexed(pipeline->ibos.current->indexCount, 1, 0, 0, 0);
	}

	TextureView getNextSurfaceTextureView()
	{
		SurfaceTexture surfaceTexture = {};
		surface.GetCurrentTexture(&surfaceTexture);
		if (surfaceTexture.status != SurfaceGetCurrentTextureStatus::SuccessOptimal &&
		    surfaceTexture.status != SurfaceGetCurrentTextureStatus::SuccessSuboptimal)
		{
			return nullptr;
		}

		wgpu::Texture texture = surfaceTexture.texture;
		format = (surfaceFormat != TextureFormat::Undefined) ? surfaceFormat : texture.GetFormat();

		TextureViewDescriptor viewDescriptor = {};
		viewDescriptor.label = "Surface texture view";
		viewDescriptor.format = format;
		viewDescriptor.dimension = TextureViewDimension::e2D;
		viewDescriptor.baseMipLevel = 0;
		viewDescriptor.mipLevelCount = 1;
		viewDescriptor.baseArrayLayer = 0;
		viewDescriptor.arrayLayerCount = 1;
		viewDescriptor.aspect = TextureAspect::All;
		return texture.CreateView(&viewDescriptor);
	}
}
