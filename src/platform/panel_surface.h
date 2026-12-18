#ifndef MANGOSU_PLATFORM_PANEL_SURFACE_H
#define MANGOSU_PLATFORM_PANEL_SURFACE_H

#include <cairo/cairo.h>
#include <cstdint>
#include <functional>

namespace mangosu::platform {

class PanelSurface {
  public:
	virtual ~PanelSurface() = default;

	virtual bool valid() const = 0;
	virtual bool closed() const = 0;
	virtual int scale() const = 0;
	virtual int screen_width() const = 0;
	virtual int screen_height() const = 0;

	// applies geometry and returns the configured size to render. returns
	// false when the backend must wait (for example a wayland configure).
	virtual bool sync(uint32_t width, uint32_t height, int left, int top,
					  uint32_t &configured_width,
					  uint32_t &configured_height) = 0;

	// returns a cairo context for the current frame buffer, or nullptr when no
	// buffer is available
	virtual cairo_t *begin_frame(int pixel_width, int pixel_height,
								 int scale) = 0;
	virtual void present_frame(uint32_t width, uint32_t height) = 0;

	std::function<void()> on_dirty;
	std::function<void()> on_closed;
};

} // namespace mangosu::platform

#endif
