#pragma once

#include <context.h>

using namespace wgpu;
namespace wgfx
{

	void init(Surface surface);

	void initSurface();

#ifdef WGFX_ENABLE_SDL
	Surface getSurface(SDL_Window* w);
#endif

	void frame();

	void initDepth();
	
}