#ifndef MANGOSU_OVERLAY_PANEL_H
#define MANGOSU_OVERLAY_PANEL_H

#include "wayland/display.h"
#include "wayland/shm_buffer.h"
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>
#include <wayland-client.h>

namespace mangosu::render {
class Painter;
}

namespace mangosu {

struct PanelSize {
	uint32_t width = 0;
	uint32_t height = 0;
	bool operator==(const PanelSize &) const = default;
};

struct PanelPlacement {
	int left = 0;
	int top = 0;
	uint32_t width = 0;
	uint32_t height = 0;
	bool visible = false;
	bool operator==(const PanelPlacement &) const = default;
};

class Panel {
  public:
	Panel(wayland::Display &display, const std::string &name_space, int margin,
		  double x, double y);
	virtual ~Panel();
	Panel(const Panel &) = delete;
	Panel &operator=(const Panel &) = delete;

	void mark_dirty() { dirty_ = true; }
	bool dirty() const { return dirty_; }
	bool closed() const { return closed_; }
	int scale() const;
	const PanelPlacement &placement() const { return placement_; }
	void render();

  protected:
	struct Size {
		double width = 0.0;
		double height = 0.0;
	};

	virtual Size measure(render::Painter &painter) = 0;
	virtual void paint(render::Painter &painter, uint32_t width,
					   uint32_t height) = 0;
	// places the panel in output coordinates; the default centres it on
	// position_x and position_y
	virtual void position(uint32_t width, uint32_t height, int &left,
						  int &top) const;

	int screen_width() const;
	int screen_height() const;
	int margin() const { return margin_; }
	double position_x() const { return position_x_; }

  private:
	static void handle_configure(void *data, zwlr_layer_surface_v1 *surface,
								 uint32_t serial, uint32_t width,
								 uint32_t height);
	static void handle_closed(void *data, zwlr_layer_surface_v1 *surface);
	static void handle_enter(void *data, wl_surface *surface,
							 wl_output *output);
	static void handle_leave(void *data, wl_surface *surface,
							 wl_output *output);

	Size measure_content();
	void update_margins(uint32_t width, uint32_t height);

	wayland::Display &display_;
	int margin_;
	double position_x_;
	double position_y_;

	wl_surface *surface_ = nullptr;
	zwlr_layer_surface_v1 *layer_ = nullptr;
	wl_output *output_ = nullptr;

	PanelSize requested_;
	PanelSize configured_;
	PanelPlacement placement_;
	bool dirty_ = true;
	bool visible_ = false;
	bool closed_ = false;

	int margin_top_ = -1;
	int margin_left_ = -1;

	std::vector<std::unique_ptr<wayland::ShmBuffer>> buffers_;
	int buffer_width_ = 0;
	int buffer_height_ = 0;
	int buffer_scale_ = 0;
};

} // namespace mangosu

#endif
