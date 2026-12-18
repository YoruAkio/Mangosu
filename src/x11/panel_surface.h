#ifndef MANGOSU_X11_PANEL_SURFACE_H
#define MANGOSU_X11_PANEL_SURFACE_H

#include "platform/cairo_buffer.h"
#include "platform/panel_surface.h"
#include "x11/display.h"
#include <X11/Xlib.h>
#include <cairo/cairo.h>
#include <memory>
#include <string>

namespace mangosu::x11 {

class PanelSurface : public platform::PanelSurface {
  public:
	PanelSurface(Display &display, std::string name_space);
	~PanelSurface() override;
	PanelSurface(const PanelSurface &) = delete;
	PanelSurface &operator=(const PanelSurface &) = delete;

	bool valid() const override { return window_ != None; }
	bool closed() const override { return closed_; }
	int scale() const override;
	int screen_width() const override;
	int screen_height() const override;

	bool sync(uint32_t width, uint32_t height, int left, int top,
			  uint32_t &configured_width, uint32_t &configured_height) override;
	cairo_t *begin_frame(int pixel_width, int pixel_height, int scale) override;
	void present_frame(uint32_t width, uint32_t height) override;

  private:
	void setup_window_properties();
	void apply_click_through();
	void update_monitor();

	Display &display_;
	std::string name_space_;
	Window window_ = None;
	GC gc_ = None;
	const Monitor *monitor_ = nullptr;

	std::unique_ptr<platform::CairoBuffer> buffer_;

	bool closed_ = false;
	bool mapped_ = true;
	int current_left_ = 0;
	int current_top_ = 0;
	uint32_t current_width_ = 0;
	uint32_t current_height_ = 0;
};

} // namespace mangosu::x11

#endif
