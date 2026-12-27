#pragma once

#include <webgpu/webgpu_cpp.h>
#ifdef WGFX_ENABLE_SDL
#include <sdl2webgpu.h>
#include <SDL3/SDL.h>
#endif
#include <memory>

using namespace wgpu;
namespace wgfx
{
    // global variable definitions
    inline Device device = nullptr;
    inline Queue queue = nullptr;
    inline Surface surface = nullptr;
    inline Adapter adapter = nullptr;
    inline Instance instance = nullptr;
    inline CommandEncoder encoder = nullptr;
    inline Limits deviceLimits = {};
    inline TextureFormat surfaceFormat = TextureFormat::Undefined;
    inline RenderPipeline pipeline;
#ifdef WGFX_ENABLE_SDL
    inline SDL_Window* window = nullptr;
#endif
    inline BufferDescriptor bufferDesc = {};
    inline TextureFormat depthTextureFormat = TextureFormat::Depth24Plus;

    inline RenderPassEncoder renderPass = nullptr;

    inline bool reset = false;
    inline bool hasTimestampQuery = false;
    inline bool hasShaderF16 = false;

    inline int samples = 1;
    inline bool multiSample = false;

    inline int width = 0;
    inline int height = 0;

    // Inline type definitions
    inline wgpu::VertexFormat vec1f = VertexFormat::Float32;
    inline wgpu::VertexFormat vec2f = VertexFormat::Float32x2;
    inline wgpu::VertexFormat vec3f = VertexFormat::Float32x3;
    inline wgpu::VertexFormat u32 = VertexFormat::Uint32;
}
