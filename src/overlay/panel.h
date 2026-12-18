#ifndef MANGOSU_OVERLAY_PANEL_H
#define MANGOSU_OVERLAY_PANEL_H

#include "platform/display.h"
#include "platform/panel_surface.h"
#include <cstdint>
#include <memory>
#include <string>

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
	Panel(platform::Display &display, const std::string &name_space, int margin,
		  double x, double y);
	virtual ~Panel();
	Panel(const Panel &) = delete;
	Panel &operator=(const Panel &) = delete;

	void mark_dirty() { dirty_ = true; }
	bool dirty() const { return dirty_; }
	bool closed() const;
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
	Size measure_content();
	PanelPlacement layout_for(uint32_t width, uint32_t height) const;

	platform::Display &display_;
	std::unique_ptr<platform::PanelSurface> surface_;
	int margin_;
	double position_x_;
	double position_y_;

	PanelSize configured_;
	PanelPlacement placement_;
	bool dirty_ = true;
	bool visible_ = false;
};

} // namespace mangosu

#endif
