#include "pipeline.h"

#include <iostream>

namespace wgfx
{
	Pipeline::Pipeline()
	{
		std::cout << "Creating render pipeline..." << std::endl;
		pipelineDesc = {};
	}

	void Pipeline::setVertexBuffer(const std::vector<float>& value)
	{
		for (auto* vbo : vbos.vertexBuffers)
		{
			if (vbo->data == value)
			{
				vbos.current = vbo;
				return;
			}
		}
		VertexBuffer* newVBO = createVertexBuffer(value);
		vbos.add(newVBO);
		vbos.current = newVBO;
	}

	void Pipeline::setIndexBuffer(const std::vector<uint32_t>& value)
	{
		for (auto* ibo : ibos.indexBuffers)
		{
			if (ibo->data == value)
			{
				ibos.current = ibo;
				return;
			}
		}
		IndexBuffer* ibo = createIndexBuffer(value);
		ibos.add(ibo);
		ibos.current = ibo;
	}

	void Pipeline::init(VertexBuffer* vertexBuffer)
	{
		samples = multiSample ? 4 : 1;

		VertexBufferLayout vertexBufferLayout = {};
		vertexBufferLayout.attributeCount = vertexBuffer->vertexAttribs.size();
		vertexBufferLayout.attributes = vertexBuffer->vertexAttribs.data();
		vertexBufferLayout.arrayStride = vertexBuffer->fields * sizeof(float);
		vertexBufferLayout.stepMode = VertexStepMode::Vertex;

		pipelineDesc.vertex.bufferCount = 1;
		pipelineDesc.vertex.buffers = &vertexBufferLayout;
		pipelineDesc.vertex.module = shaderModule;
		pipelineDesc.vertex.entryPoint = "vs_main";

		pipelineDesc.primitive.topology = vertexBuffer->topology;
		pipelineDesc.primitive.stripIndexFormat = IndexFormat::Undefined;
		pipelineDesc.primitive.frontFace = FrontFace::CCW;
		pipelineDesc.primitive.cullMode = CullMode::Back;

		FragmentState fragmentState = {};
		pipelineDesc.fragment = &fragmentState;
		fragmentState.module = shaderModule;
		fragmentState.entryPoint = "fs_main";

		BlendState blendState = {};
		blendState.color.srcFactor = BlendFactor::SrcAlpha;
		blendState.color.dstFactor = BlendFactor::OneMinusSrcAlpha;
		blendState.color.operation = BlendOperation::Add;
		blendState.alpha.srcFactor = BlendFactor::Zero;
		blendState.alpha.dstFactor = BlendFactor::One;
		blendState.alpha.operation = BlendOperation::Add;

		ColorTargetState colorTarget[4] = {};
		for (int i = 0; i < 4; ++i)
		{
			colorTarget[i].format = surfaceFormat;
			colorTarget[i].blend = &blendState;
			colorTarget[i].writeMask = ColorWriteMask::All;
		}

		if (targets != 0)
		{
			fragmentState.targetCount = targets;
			fragmentState.targets = colorTarget;
		}
		else
		{
			fragmentState.targetCount = 0;
			fragmentState.targets = nullptr;
		}

		DepthStencilState depthStencilState = {};
		depthStencilState.depthCompare = CompareFunction::Less;
		depthStencilState.depthWriteEnabled = depthWrite ? OptionalBool::True : OptionalBool::False;
		depthStencilState.format = depthTextureFormat;
		depthStencilState.stencilReadMask = 0;
		depthStencilState.stencilWriteMask = 0;
		pipelineDesc.depthStencil = useDepth ? &depthStencilState : nullptr;

		pipelineDesc.multisample.count = samples;
		pipelineDesc.multisample.mask = ~0u;
		pipelineDesc.multisample.alphaToCoverageEnabled = false;

		uniforms.touch();

		PipelineLayoutDescriptor layoutDesc = {};
		layoutDesc.bindGroupLayoutCount = 1;
		layoutDesc.bindGroupLayouts = &uniforms.bindGroupLayout;
		PipelineLayout layout = device.CreatePipelineLayout(&layoutDesc);
		pipelineDesc.layout = layout;

		pipeline = device.CreateRenderPipeline(&pipelineDesc);
		std::cout << "Render pipeline created" << std::endl;
	}

	Pipeline* loadPipeline(std::string source)
	{
		ShaderSourceWGSL wgslDesc = {};
		wgslDesc.code = source.c_str();

		ShaderModuleDescriptor shaderDesc = {};
		shaderDesc.nextInChain = &wgslDesc;

		ShaderModule shaderModule = device.CreateShaderModule(&shaderDesc);

		Pipeline* pipeline = new Pipeline();
		pipeline->shaderModule = shaderModule;
		pipelines.push_back(pipeline);
		return pipeline;
	}
}
