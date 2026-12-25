#pragma once

#include "pipeline.h"

#include <iostream>
#include <vector>

namespace wgfx
{
	inline TextureView offscreenView = nullptr;
	inline wgpu::Texture offscreenTexture;
	inline TextureFormat format = wgpu::TextureFormat::Undefined;

	struct DepthTexture
	{
		TextureView depthView = nullptr;
		wgpu::Texture depthTexture = nullptr;
		bool useDepth = false;

		DepthTexture(int x = 0, int y = 0) { init(x, y); }

		void init(int x, int y)
		{
			TextureDescriptor depthTextureDesc = {};
			depthTextureDesc.dimension = TextureDimension::e2D;
			depthTextureDesc.format = depthTextureFormat;
			depthTextureDesc.mipLevelCount = 1;
			depthTextureDesc.sampleCount = samples;
			depthTextureDesc.size = {
				static_cast<uint32_t>(x == 0 ? width : x),
				static_cast<uint32_t>(y == 0 ? height : y),
				1
			};
			depthTextureDesc.usage = TextureUsage::RenderAttachment | TextureUsage::TextureBinding;
			depthTextureDesc.viewFormatCount = 1;
			depthTextureDesc.viewFormats = &depthTextureFormat;
			depthTexture = device.CreateTexture(&depthTextureDesc);

			TextureViewDescriptor depthTextureViewDesc = {};
			depthTextureViewDesc.aspect = TextureAspect::DepthOnly;
			depthTextureViewDesc.baseArrayLayer = 0;
			depthTextureViewDesc.arrayLayerCount = 1;
			depthTextureViewDesc.baseMipLevel = 0;
			depthTextureViewDesc.mipLevelCount = 1;
			depthTextureViewDesc.dimension = TextureViewDimension::e2D;
			depthTextureViewDesc.format = depthTextureFormat;
			depthView = depthTexture.CreateView(&depthTextureViewDesc);
			if (!depthView)
				std::cerr << "Failed to create depth texture!\n";
		}
	};

	struct ColorTexture
	{
	public:
		TextureView colorView = nullptr;
		wgpu::Texture colorTexture = nullptr;
		bool isSurfaceTexture = false;

		ColorTexture(bool useSurface = true) : isSurfaceTexture(useSurface)
		{
			if (!useSurface) init();
		}

		void init()
		{
			TextureDescriptor colorDesc = {};
			colorDesc.usage = TextureUsage::RenderAttachment | TextureUsage::TextureBinding | TextureUsage::CopySrc;
			colorDesc.size = { static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1 };
			colorDesc.format = TextureFormat::BGRA8UnormSrgb;
			colorDesc.sampleCount = 1;
			colorDesc.mipLevelCount = 1;
			colorDesc.dimension = TextureDimension::e2D;

			colorTexture = device.CreateTexture(&colorDesc);
			colorView = colorTexture.CreateView();
			if (!colorView)
				std::cerr << "Failed to create color texture!\n";
		}
	};

	TextureView getNextSurfaceTextureView();

	inline void touch(ColorTexture* colorTex)
	{
		colorTex->colorView = getNextSurfaceTextureView();
		if (!colorTex->colorView)
			return;

		CommandEncoderDescriptor encoderDesc = {};
		encoderDesc.label = "Frame command encoder";
		encoder = device.CreateCommandEncoder(&encoderDesc);
		stagingRing.flush(encoder);
		reset = true;
	}

	struct RenderPass
	{
	public:
		RenderPassEncoder renderPass = nullptr;
		Color clearValue = { 1.0, 0.0, 0.0, 0.0 };
		std::vector<ColorTexture*> colors;
		DepthTexture* depth = nullptr;
		bool shouldClear = true;

		void addTarget(ColorTexture* color) { colors.push_back(color); }
		void addTarget(DepthTexture* d) { d->useDepth = true; this->depth = d; }

		RenderPass();
		~RenderPass()
		{
			if (renderPass)
			{
				renderPass.End();
				renderPass = nullptr;
			}
		}

		void end();
		void setClear(Color color);
		void draw(Pipeline* pipeline);

		void prepare(const PassTimestampWrites* timestampWrites = nullptr)
		{
			std::vector<RenderPassColorAttachment> colorAttachments;
			colorAttachments.reserve(colors.size());

			for (size_t i = 0; i < colors.size(); ++i)
			{
				if (!colors[i]->colorView)
				{
					std::cerr << "Invalid color view at index " << i << std::endl;
					return;
				}
				RenderPassColorAttachment attachment = {};
				attachment.view = colors[i]->colorView;
				attachment.resolveTarget = nullptr;
				attachment.loadOp = shouldClear ? LoadOp::Clear : LoadOp::Load;
				attachment.storeOp = StoreOp::Store;
				attachment.clearValue = clearValue;
				attachment.depthSlice = kDepthSliceUndefined;
				colorAttachments.push_back(attachment);
			}

			RenderPassDescriptor renderPassDesc = {};
			renderPassDesc.colorAttachmentCount = colorAttachments.size();
			renderPassDesc.colorAttachments = colorAttachments.data();
			renderPassDesc.timestampWrites = timestampWrites;

			RenderPassDepthStencilAttachment depthStencilAttachment = {};
			if (depth && depth->depthView && depth->useDepth)
			{
				depthStencilAttachment.view = depth->depthView;
				depthStencilAttachment.depthClearValue = 1.0f;
				depthStencilAttachment.depthLoadOp = LoadOp::Clear;
				depthStencilAttachment.depthStoreOp = StoreOp::Store;
				depthStencilAttachment.depthReadOnly = false;
				depthStencilAttachment.stencilClearValue = 0;
				depthStencilAttachment.stencilLoadOp = LoadOp::Undefined;
				depthStencilAttachment.stencilStoreOp = StoreOp::Undefined;
				depthStencilAttachment.stencilReadOnly = true;
				renderPassDesc.depthStencilAttachment = &depthStencilAttachment;
			}
			else
			{
				renderPassDesc.depthStencilAttachment = nullptr;
			}

			stagingRing.flush(encoder);
			renderPass = encoder.BeginRenderPass(&renderPassDesc);
			wgfx::renderPass = renderPass;
			if (!renderPass)
				std::cerr << "Failed to begin render pass!" << std::endl;
		}
	};
}
