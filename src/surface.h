#pragma once

#include <context.h>
#include <functional>

using namespace wgpu;
namespace wgfx
{

	void init(Surface surface);
#ifdef __EMSCRIPTEN__
	void initAsync(Surface surface, std::function<void()> onReady);
#endif

	void initSurface();

#ifdef WGFX_ENABLE_SDL
	Surface getSurface(SDL_Window* w);
#endif

	void frame();

	void initDepth();
	
}