#include "surface.h"
#include "renderpass.h"
#include "staging.h"

#include <algorithm>
#include <iostream>
#include <vector>

namespace wgfx
{
	namespace
	{
		void configureDevice(std::function<void()> onReady)
		{
			std::vector<FeatureName> features;
			if (adapter.HasFeature(FeatureName::TimestampQuery))
			{
				features.push_back(FeatureName::TimestampQuery);
				hasTimestampQuery = true;
			}
			if (adapter.HasFeature(FeatureName::ShaderF16))
			{
				features.push_back(FeatureName::ShaderF16);
				hasShaderF16 = true;
			}

			DeviceDescriptor deviceDesc = {};
			deviceDesc.label = "Voxy Dawn Device";
			deviceDesc.requiredFeatureCount = features.size();
			deviceDesc.requiredFeatures = features.empty() ? nullptr : features.data();
			deviceDesc.SetDeviceLostCallback(
				CallbackMode::AllowSpontaneous,
				[](const Device&, DeviceLostReason reason, StringView message) {
					std::cerr << "Device lost (" << static_cast<int>(reason) << "): "
					          << std::string_view(message.data, message.length) << std::endl;
				});
			deviceDesc.SetUncapturedErrorCallback(
				[](const Device&, ErrorType type, StringView message) {
					std::cerr << "Uncaptured WebGPU error (" << static_cast<int>(type) << "): "
					          << std::string_view(message.data, message.length) << std::endl;
				});

#ifdef __EMSCRIPTEN__
			adapter.RequestDevice(
				&deviceDesc,
				CallbackMode::AllowSpontaneous,
				[onReady = std::move(onReady)](RequestDeviceStatus status, Device d, StringView message) {
					if (status == RequestDeviceStatus::Success)
					{
						device = std::move(d);
						std::cout << "Got WebGPU device" << std::endl;
						device.GetLimits(&deviceLimits);
						queue = device.GetQueue();
						initSurface();
						if (onReady)
							onReady();
					}
					else
					{
						std::cerr << "Failed to request WebGPU device: "
						          << std::string_view(message.data, message.length) << std::endl;
					}
				});
#else
			// Sparse voxel pools grow in powers of two as caves stream in.
			Limits supported{}, requested{};
			adapter.GetLimits(&supported);
			const auto capacity = std::min<uint64_t>(512ull << 20,
			    std::min(supported.maxBufferSize, supported.maxStorageBufferBindingSize));
			requested.maxStorageBufferBindingSize = capacity;
			requested.maxBufferSize = std::max<uint64_t>(256ull << 20, capacity);
			deviceDesc.requiredLimits = &requested;
			Future deviceFuture = adapter.RequestDevice(
				&deviceDesc,
				CallbackMode::WaitAnyOnly,
				[](RequestDeviceStatus status, Device d, StringView message) {
					if (status == RequestDeviceStatus::Success)
					{
						device = std::move(d);
					}
					else
					{
						std::cerr << "Failed to request WebGPU device: "
						          << std::string_view(message.data, message.length) << std::endl;
					}
				});
			instance.WaitAny(deviceFuture, UINT64_MAX);
			std::cout << "Got Dawn device" << std::endl;

			device.GetLimits(&deviceLimits);
			queue = device.GetQueue();

			initSurface();
			if (onReady)
				onReady();
#endif
		}
	} // namespace

	void init(Surface surf)
	{
#ifdef __EMSCRIPTEN__
		initAsync(std::move(surf), {});
#else
		// Request adapter synchronously using Dawn's WaitAny.
		RequestAdapterOptions adapterOpts = {};
		adapterOpts.compatibleSurface = surf;

		Future adapterFuture = instance.RequestAdapter(
			&adapterOpts,
			CallbackMode::WaitAnyOnly,
			[](RequestAdapterStatus status, Adapter a, StringView message) {
				if (status == RequestAdapterStatus::Success)
				{
					adapter = std::move(a);
				}
				else
				{
					std::cerr << "Failed to request WebGPU adapter: "
					          << std::string_view(message.data, message.length) << std::endl;
				}
			});
		instance.WaitAny(adapterFuture, UINT64_MAX);
		std::cout << "Got Dawn adapter" << std::endl;

		configureDevice({});
#endif
	}

#ifdef __EMSCRIPTEN__
	void initAsync(Surface surf, std::function<void()> onReady)
	{
		RequestAdapterOptions adapterOpts = {};
		adapterOpts.compatibleSurface = surf;
		adapterOpts.powerPreference = PowerPreference::HighPerformance;

		instance.RequestAdapter(
			&adapterOpts,
			CallbackMode::AllowSpontaneous,
			[onReady = std::move(onReady)](RequestAdapterStatus status, Adapter a, StringView message) {
				if (status == RequestAdapterStatus::Success)
				{
					adapter = std::move(a);
					std::cout << "Got WebGPU adapter" << std::endl;
					configureDevice(std::move(onReady));
				}
				else
				{
					std::cerr << "Failed to request WebGPU adapter: "
					          << std::string_view(message.data, message.length) << std::endl;
				}
			});
	}
#endif

	void initSurface()
	{
#ifdef WGFX_ENABLE_SDL
		SDL_GetWindowSize(window, &width, &height);
#endif
		if (width <= 0 || height <= 0)
			return;

		std::cout << "Creating swapchain..." << std::endl;
		SurfaceConfiguration config = {};
		config.width = static_cast<uint32_t>(width);
		config.height = static_cast<uint32_t>(height);
		config.usage = TextureUsage::RenderAttachment;
		surfaceFormat = TextureFormat::BGRA8UnormSrgb;
#ifdef __EMSCRIPTEN__
		TextureFormat swapchainFormat = TextureFormat::BGRA8Unorm;
		SurfaceCapabilities caps = {};
		if (surface.GetCapabilities(adapter, &caps) == Status::Success && caps.formatCount > 0)
		{
			swapchainFormat = caps.formats[0];
			for (size_t i = 0; i < caps.formatCount; ++i)
			{
				if (caps.formats[i] == TextureFormat::BGRA8Unorm ||
				    caps.formats[i] == TextureFormat::RGBA8Unorm ||
				    caps.formats[i] == TextureFormat::BGRA8UnormSrgb ||
				    caps.formats[i] == TextureFormat::RGBA8UnormSrgb)
				{
					swapchainFormat = caps.formats[i];
					break;
				}
			}
		}

		// DDA/pathtrace shaders output linear RGB (pow(color, 2.2)), so render through
		// an sRGB view so WebGPU performs hardware linear -> sRGB encoding on browsers.
		TextureFormat srgbViewFormat = TextureFormat::Undefined;
		if (swapchainFormat == TextureFormat::BGRA8Unorm)
			srgbViewFormat = TextureFormat::BGRA8UnormSrgb;
		else if (swapchainFormat == TextureFormat::RGBA8Unorm)
			srgbViewFormat = TextureFormat::RGBA8UnormSrgb;

		if (srgbViewFormat != TextureFormat::Undefined)
		{
			config.format = swapchainFormat;
			config.viewFormatCount = 1;
			config.viewFormats = &srgbViewFormat;
			surfaceFormat = srgbViewFormat;
		}
		else
		{
			config.format = swapchainFormat;
			surfaceFormat = swapchainFormat;
		}
#else
		config.format = surfaceFormat;
#endif
		config.device = device;
		config.presentMode = PresentMode::Fifo;
		config.alphaMode = CompositeAlphaMode::Auto;

		surface.Configure(&config);
	}

#ifdef WGFX_ENABLE_SDL
	Surface getSurface(SDL_Window* w)
	{
		window = w;
#ifdef __EMSCRIPTEN__
		instance = CreateInstance(nullptr);
#else
		InstanceFeatureName timedWaitAny = InstanceFeatureName::TimedWaitAny;
		InstanceDescriptor instDesc = {};
		instDesc.requiredFeatureCount = 1;
		instDesc.requiredFeatures = &timedWaitAny;
		instance = CreateInstance(&instDesc);
#endif

		std::cout << "Requesting adapter..." << std::endl;
		WGPUSurface rawSurface = SDL_GetWGPUSurface(instance.Get(), w);
		surface = Surface::Acquire(rawSurface);
		return surface;
	}
#endif

	void frame()
	{
		reset = true;
		stagingRing.flush(encoder);
		CommandBufferDescriptor cmdBufferDescriptor = {};
		cmdBufferDescriptor.label = "Command buffer";
		CommandBuffer command = encoder.Finish(&cmdBufferDescriptor);
		encoder = nullptr;

		queue.Submit(1, &command);
		stagingRing.onSubmitted();
#ifndef __EMSCRIPTEN__
		surface.Present();
		instance.ProcessEvents();
#endif
	}
}
