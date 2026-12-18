#include "overlay/panel.h"
#include "render/painter.h"
#include <algorithm>
#include <cairo/cairo.h>
#include <cmath>

namespace mangosu {

Panel::Panel(platform::Display &display, const std::string &name_space,
			 int margin, double x, double y)
	: display_(display), surface_(display.create_panel_surface(name_space)),
	  margin_(margin), position_x_(x), position_y_(y) {
	if (surface_) {
		surface_->on_dirty = [this] { mark_dirty(); };
		surface_->on_closed = [this] { mark_dirty(); };
	}
}

Panel::~Panel() = default;

bool Panel::closed() const { return !surface_ || surface_->closed(); }

int Panel::scale() const { return surface_ ? surface_->scale() : 1; }

int Panel::screen_width() const {
	return surface_ ? surface_->screen_width() : 1920;
}

int Panel::screen_height() const {
	return surface_ ? surface_->screen_height() : 1080;
}

Panel::Size Panel::measure_content() {
	cairo_surface_t *recording =
		cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, nullptr);
	cairo_t *cairo = cairo_create(recording);
	Size size;
	{
		render::Painter painter(cairo, 1.0);
		size = measure(painter);
	}
	cairo_destroy(cairo);
	cairo_surface_destroy(recording);
	return size;
}

PanelPlacement Panel::layout_for(uint32_t width, uint32_t height) const {
	PanelPlacement placement;
	placement.width = width;
	placement.height = height;
	placement.visible = visible_;

	int left = margin_;
	int top = margin_;
	position(width, height, left, top);
	left = std::max(left, margin_);
	top = std::max(top, margin_);
	placement.left = left;
	placement.top = top;
	return placement;
}

void Panel::position(uint32_t width, uint32_t height, int &left,
					 int &top) const {
	int screen_w = screen_width();
	int screen_h = screen_height();
	int panel_width = static_cast<int>(width);
	int panel_height = static_cast<int>(height);

	// positions are the panel centre as a fraction of the output; margins keep
	// the panel fully on screen no matter where that centre lands
	int target_left = static_cast<int>(
		std::lround(screen_w * position_x_ - panel_width / 2.0));
	int target_top = static_cast<int>(
		std::lround(screen_h * position_y_ - panel_height / 2.0));
	int max_left = std::max(screen_w - panel_width - margin_, margin_);
	int max_top = std::max(screen_h - panel_height - margin_, margin_);
	left = std::clamp(target_left, margin_, max_left);
	top = std::clamp(target_top, margin_, max_top);
}

void Panel::render() {
	if (!surface_ || surface_->closed())
		return;

	Size content = measure_content();
	visible_ = content.width >= 1.0 && content.height >= 1.0;

	PanelSize wanted{
		.width =
			visible_ ? static_cast<uint32_t>(std::ceil(content.width)) : 1u,
		.height =
			visible_ ? static_cast<uint32_t>(std::ceil(content.height)) : 1u,
	};
	PanelPlacement next = layout_for(wanted.width, wanted.height);
	placement_ = next;

	uint32_t configured_width = 0;
	uint32_t configured_height = 0;
	if (!surface_->sync(wanted.width, wanted.height, next.left, next.top,
						configured_width, configured_height))
		return;
	configured_ = {.width = configured_width, .height = configured_height};
	if (configured_.width == 0 || configured_.height == 0)
		return;

	int buffer_scale = surface_->scale();
	int pixel_width =
		std::max(static_cast<int>(configured_.width) * buffer_scale, 1);
	int pixel_height =
		std::max(static_cast<int>(configured_.height) * buffer_scale, 1);

	cairo_t *cairo =
		surface_->begin_frame(pixel_width, pixel_height, buffer_scale);
	if (!cairo)
		return;

	{
		render::Painter painter(cairo, buffer_scale);
		painter.clear();
		if (visible_)
			paint(painter, configured_.width, configured_.height);
	}

	surface_->present_frame(configured_.width, configured_.height);
	dirty_ = false;
}

} // namespace mangosu
