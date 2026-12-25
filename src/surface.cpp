#include "surface.h"
#include "renderpass.h"
#include "staging.h"

#include <iostream>
#include <vector>

namespace wgfx
{
	void init(Surface surf)
	{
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

		std::vector<FeatureName> features;
		if (adapter.HasFeature(FeatureName::TimestampQuery))
		{
			features.push_back(FeatureName::TimestampQuery);
			hasTimestampQuery = true;
		}
		if (adapter.HasFeature(FeatureName::ShaderF16))
		{
			features.push_back(FeatureName::ShaderF16);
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
	}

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
		config.format = surfaceFormat;
		config.device = device;
		config.presentMode = PresentMode::Fifo;
		config.alphaMode = CompositeAlphaMode::Auto;

		surface.Configure(&config);
	}

#ifdef WGFX_ENABLE_SDL
	Surface getSurface(SDL_Window* w)
	{
		window = w;
		InstanceFeatureName timedWaitAny = InstanceFeatureName::TimedWaitAny;
		InstanceDescriptor instDesc = {};
		instDesc.requiredFeatureCount = 1;
		instDesc.requiredFeatures = &timedWaitAny;
		instance = CreateInstance(&instDesc);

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
		surface.Present();
		instance.ProcessEvents();
	}
}
