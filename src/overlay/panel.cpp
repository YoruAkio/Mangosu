#include "overlay/panel.h"
#include "render/painter.h"
#include <algorithm>
#include <cairo/cairo.h>
#include <cmath>
#include <cstdio>

namespace mangosu {

Panel::Panel(wayland::Display &display, const std::string &name_space,
			 uint32_t anchor, int margin, double vertical_position)
	: display_(display), anchor_(anchor), margin_(margin),
	  vertical_position_(vertical_position) {
	surface_ = wl_compositor_create_surface(display_.compositor());
	if (!surface_) {
		std::fprintf(stderr, "mangosu: unable to create wayland surface\n");
		closed_ = true;
		return;
	}

	static const wl_surface_listener surface_listener = {
		.enter = handle_enter,
		.leave = handle_leave,
	};
	wl_surface_add_listener(surface_, &surface_listener, this);

	wl_region *input = wl_compositor_create_region(display_.compositor());
	wl_surface_set_input_region(surface_, input);
	wl_region_destroy(input);

	layer_ = zwlr_layer_shell_v1_get_layer_surface(
		display_.layer_shell(), surface_, nullptr,
		ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, name_space.c_str());
	if (!layer_) {
		std::fprintf(stderr, "mangosu: unable to create layer surface\n");
		closed_ = true;
		return;
	}

	static const zwlr_layer_surface_v1_listener layer_listener = {
		.configure = handle_configure,
		.closed = handle_closed,
	};
	zwlr_layer_surface_v1_add_listener(layer_, &layer_listener, this);
	zwlr_layer_surface_v1_set_anchor(layer_, anchor_);
	zwlr_layer_surface_v1_set_exclusive_zone(layer_, -1);
	zwlr_layer_surface_v1_set_size(layer_, 1, 1);
	wl_surface_commit(surface_);
}

Panel::~Panel() {
	buffers_.clear();
	if (layer_)
		zwlr_layer_surface_v1_destroy(layer_);
	if (surface_)
		wl_surface_destroy(surface_);
}

int Panel::scale() const {
	if (output_)
		return display_.scale_of(output_);
	return display_.default_scale();
}

int Panel::screen_width() const {
	if (output_)
		return display_.screen_width_of(output_);
	return display_.default_screen_width();
}

int Panel::screen_height() const {
	if (output_)
		return display_.screen_height_of(output_);
	return display_.default_screen_height();
}

void Panel::handle_configure(void *data, zwlr_layer_surface_v1 *surface,
							 uint32_t serial, uint32_t width, uint32_t height) {
	auto *panel = static_cast<Panel *>(data);
	zwlr_layer_surface_v1_ack_configure(surface, serial);
	panel->configured_.width = std::max(width, 1u);
	panel->configured_.height = std::max(height, 1u);
	panel->dirty_ = true;
}

void Panel::handle_closed(void *data, zwlr_layer_surface_v1 *) {
	static_cast<Panel *>(data)->closed_ = true;
}

void Panel::handle_enter(void *data, wl_surface *, wl_output *output) {
	auto *panel = static_cast<Panel *>(data);
	if (panel->output_ == output)
		return;
	panel->output_ = output;
	panel->dirty_ = true;
}

void Panel::handle_leave(void *, wl_surface *, wl_output *) {}

Panel::Size Panel::measure_content() {
	cairo_surface_t *surface =
		cairo_recording_surface_create(CAIRO_CONTENT_COLOR_ALPHA, nullptr);
	cairo_t *cairo = cairo_create(surface);
	Size size;
	{
		render::Painter painter(cairo, 1.0);
		size = measure(painter);
	}
	cairo_destroy(cairo);
	cairo_surface_destroy(surface);
	return size;
}

void Panel::update_margins(uint32_t height) {
	int top = 0;
	int right = 0;
	int bottom = 0;
	int left = 0;
	if (anchor_ & ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP)
		top = margin_;
	if (anchor_ & ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM)
		bottom = margin_;
	if (anchor_ & ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT)
		left = margin_;
	if (anchor_ & ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT)
		right = margin_;

	if (vertical_position_ >= 0.0 &&
		(anchor_ & ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP)) {
		int screen = screen_height();
		int panel = static_cast<int>(height);
		int target = static_cast<int>(
			std::lround(screen * vertical_position_ - panel / 2.0));
		int max_top = std::max(screen - panel - margin_, margin_);
		top = std::clamp(target, margin_, max_top);
	}

	if (top == margin_top_ && right == margin_right_ &&
		bottom == margin_bottom_ && left == margin_left_)
		return;

	margin_top_ = top;
	margin_right_ = right;
	margin_bottom_ = bottom;
	margin_left_ = left;
	zwlr_layer_surface_v1_set_margin(layer_, top, right, bottom, left);
}

void Panel::render() {
	if (!surface_ || !layer_ || closed_)
		return;

	Size content = measure_content();
	visible_ = content.width >= 1.0 && content.height >= 1.0;

	PanelSize wanted{
		.width =
			visible_ ? static_cast<uint32_t>(std::ceil(content.width)) : 1u,
		.height =
			visible_ ? static_cast<uint32_t>(std::ceil(content.height)) : 1u,
	};

	update_margins(wanted.height);

	if (!(wanted == requested_)) {
		requested_ = wanted;
		zwlr_layer_surface_v1_set_size(layer_, wanted.width, wanted.height);
		wl_surface_commit(surface_);
		return;
	}

	if (configured_.width == 0 || configured_.height == 0)
		return;

	int buffer_scale = scale();
	int pixel_width =
		std::max(static_cast<int>(configured_.width) * buffer_scale, 1);
	int pixel_height =
		std::max(static_cast<int>(configured_.height) * buffer_scale, 1);

	if (pixel_width != buffer_width_ || pixel_height != buffer_height_ ||
		buffer_scale != buffer_scale_) {
		buffers_.clear();
		buffer_width_ = pixel_width;
		buffer_height_ = pixel_height;
		buffer_scale_ = buffer_scale;
	}

	wayland::ShmBuffer *buffer = nullptr;
	for (auto &candidate : buffers_) {
		if (!candidate->busy()) {
			buffer = candidate.get();
			break;
		}
	}
	if (!buffer) {
		if (buffers_.size() >= 2)
			return;
		auto created = std::make_unique<wayland::ShmBuffer>(
			display_.shm(), pixel_width, pixel_height);
		if (!created->valid()) {
			dirty_ = false;
			return;
		}
		buffer = created.get();
		buffers_.push_back(std::move(created));
	}

	{
		render::Painter painter(buffer->cairo(), buffer_scale);
		painter.clear();
		if (visible_)
			paint(painter, configured_.width, configured_.height);
	}

	wl_surface_set_buffer_scale(surface_, buffer_scale);
	wl_surface_attach(surface_, buffer->buffer(), 0, 0);
	wl_surface_damage(surface_, 0, 0, static_cast<int32_t>(configured_.width),
					  static_cast<int32_t>(configured_.height));
	wl_surface_commit(surface_);
	buffer->mark_busy();
	dirty_ = false;
}

} // namespace mangosu
