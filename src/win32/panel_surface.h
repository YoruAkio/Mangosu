#ifndef MANGOSU_WIN32_PANEL_SURFACE_H
#define MANGOSU_WIN32_PANEL_SURFACE_H

#ifdef _WIN32

#include "platform/panel_surface.h"
#include <cairo/cairo.h>
#include <cstdint>
#include <string>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace mangosu::win32 {

class Display;

class PanelSurface : public platform::PanelSurface {
  public:
	PanelSurface(Display &display, std::string name_space);
	~PanelSurface() override;
	PanelSurface(const PanelSurface &) = delete;
	PanelSurface &operator=(const PanelSurface &) = delete;

	bool valid() const override { return hwnd_ != nullptr; }
	bool closed() const override { return closed_; }
	int scale() const override;
	int screen_width() const override;
	int screen_height() const override;

	bool sync(uint32_t width, uint32_t height, int left, int top,
			  uint32_t &configured_width, uint32_t &configured_height) override;
	cairo_t *begin_frame(int pixel_width, int pixel_height, int scale) override;
	void present_frame(uint32_t width, uint32_t height) override;

  private:
	bool ensure_window();
	void destroy_buffer();
	bool ensure_buffer(int width, int height);
	void update_visibility();

	Display &display_;
	std::string name_space_;
	HWND hwnd_ = nullptr;
	bool closed_ = false;

	HDC mem_dc_ = nullptr;
	HBITMAP dib_ = nullptr;
	HBITMAP old_bitmap_ = nullptr;
	void *bits_ = nullptr;
	cairo_surface_t *surface_ = nullptr;
	cairo_t *cairo_ = nullptr;
	int buffer_width_ = 0;
	int buffer_height_ = 0;

	int left_ = 0;
	int top_ = 0;
	uint32_t logical_width_ = 1;
	uint32_t logical_height_ = 1;
	bool visible_ = false;
};

} // namespace mangosu::win32

#endif
#endif
