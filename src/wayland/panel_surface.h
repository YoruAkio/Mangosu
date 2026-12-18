#ifndef MANGOSU_WAYLAND_PANEL_SURFACE_H
#define MANGOSU_WAYLAND_PANEL_SURFACE_H

#include "platform/panel_surface.h"
#include "wayland/display.h"
#include "wayland/shm_buffer.h"
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include <memory>
#include <string>
#include <vector>
#include <wayland-client.h>

namespace mangosu::wayland {

class PanelSurface : public platform::PanelSurface {
  public:
	PanelSurface(Display &display, const std::string &name_space);
	~PanelSurface() override;
	PanelSurface(const PanelSurface &) = delete;
	PanelSurface &operator=(const PanelSurface &) = delete;

	bool valid() const override {
		return surface_ != nullptr && layer_ != nullptr;
	}
	bool closed() const override { return closed_; }
	int scale() const override;
	int screen_width() const override;
	int screen_height() const override;

	bool sync(uint32_t width, uint32_t height, int left, int top,
			  uint32_t &configured_width, uint32_t &configured_height) override;
	cairo_t *begin_frame(int pixel_width, int pixel_height, int scale) override;
	void present_frame(uint32_t width, uint32_t height) override;

  private:
	static void handle_configure(void *data, zwlr_layer_surface_v1 *surface,
								 uint32_t serial, uint32_t width,
								 uint32_t height);
	static void handle_closed(void *data, zwlr_layer_surface_v1 *surface);
	static void handle_enter(void *data, wl_surface *surface,
							 wl_output *output);
	static void handle_leave(void *data, wl_surface *surface,
							 wl_output *output);

	Display &display_;
	wl_surface *surface_ = nullptr;
	zwlr_layer_surface_v1 *layer_ = nullptr;
	wl_output *output_ = nullptr;

	uint32_t requested_width_ = 0;
	uint32_t requested_height_ = 0;
	uint32_t configured_width_ = 0;
	uint32_t configured_height_ = 0;
	int margin_top_ = -1;
	int margin_left_ = -1;
	bool closed_ = false;

	std::vector<std::unique_ptr<ShmBuffer>> buffers_;
	int buffer_width_ = 0;
	int buffer_height_ = 0;
	int buffer_scale_ = 0;
	ShmBuffer *current_buffer_ = nullptr;
};

} // namespace mangosu::wayland

#endif
