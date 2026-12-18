#include "wayland/panel_surface.h"
#include <algorithm>
#include <cstdio>

namespace mangosu::wayland {

PanelSurface::PanelSurface(Display &display, const std::string &name_space)
	: display_(display) {
	output_ = display_.game_output();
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
		display_.layer_shell(), surface_, output_,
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
	zwlr_layer_surface_v1_set_anchor(layer_,
									 ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
										 ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT);
	zwlr_layer_surface_v1_set_exclusive_zone(layer_, -1);
	zwlr_layer_surface_v1_set_size(layer_, 1, 1);
	wl_surface_commit(surface_);
}

PanelSurface::~PanelSurface() {
	buffers_.clear();
	if (layer_)
		zwlr_layer_surface_v1_destroy(layer_);
	if (surface_)
		wl_surface_destroy(surface_);
}

int PanelSurface::scale() const {
	if (output_)
		return display_.scale_of(output_);
	return display_.default_scale();
}

int PanelSurface::screen_width() const {
	if (output_)
		return display_.screen_width_of(output_);
	return display_.default_screen_width();
}

int PanelSurface::screen_height() const {
	if (output_)
		return display_.screen_height_of(output_);
	return display_.default_screen_height();
}

void PanelSurface::handle_configure(void *data, zwlr_layer_surface_v1 *surface,
									uint32_t serial, uint32_t width,
									uint32_t height) {
	auto *panel = static_cast<PanelSurface *>(data);
	zwlr_layer_surface_v1_ack_configure(surface, serial);
	panel->configured_width_ = std::max(width, 1u);
	panel->configured_height_ = std::max(height, 1u);
	if (panel->on_dirty)
		panel->on_dirty();
}

void PanelSurface::handle_closed(void *data, zwlr_layer_surface_v1 *) {
	auto *panel = static_cast<PanelSurface *>(data);
	panel->closed_ = true;
	if (panel->on_closed)
		panel->on_closed();
}

void PanelSurface::handle_enter(void *data, wl_surface *, wl_output *output) {
	auto *panel = static_cast<PanelSurface *>(data);
	// panels bound to the game output ignore transient enters for other
	// outputs; only learn the compositor choice when the panel is unbound
	if (panel->output_)
		return;
	panel->output_ = output;
	if (panel->on_dirty)
		panel->on_dirty();
}

void PanelSurface::handle_leave(void *, wl_surface *, wl_output *) {}

bool PanelSurface::sync(uint32_t width, uint32_t height, int left, int top,
						uint32_t &configured_width,
						uint32_t &configured_height) {
	if (!surface_ || !layer_ || closed_)
		return false;

	if (top != margin_top_ || left != margin_left_) {
		margin_top_ = top;
		margin_left_ = left;
		zwlr_layer_surface_v1_set_margin(layer_, top, 0, 0, left);
	}

	if (width != requested_width_ || height != requested_height_) {
		requested_width_ = width;
		requested_height_ = height;
		zwlr_layer_surface_v1_set_size(layer_, width, height);
		wl_surface_commit(surface_);
		return false;
	}

	if (configured_width_ == 0 || configured_height_ == 0)
		return false;

	configured_width = configured_width_;
	configured_height = configured_height_;
	return true;
}

cairo_t *PanelSurface::begin_frame(int pixel_width, int pixel_height,
								   int scale) {
	if (pixel_width != buffer_width_ || pixel_height != buffer_height_ ||
		scale != buffer_scale_) {
		buffers_.clear();
		buffer_width_ = pixel_width;
		buffer_height_ = pixel_height;
		buffer_scale_ = scale;
	}

	ShmBuffer *buffer = nullptr;
	for (auto &candidate : buffers_) {
		if (!candidate->busy()) {
			buffer = candidate.get();
			break;
		}
	}
	if (!buffer) {
		if (buffers_.size() >= 2)
			return nullptr;
		auto created = std::make_unique<ShmBuffer>(display_.shm(), pixel_width,
												   pixel_height);
		if (!created->valid())
			return nullptr;
		buffer = created.get();
		buffers_.push_back(std::move(created));
	}

	current_buffer_ = buffer;
	return buffer->cairo();
}

void PanelSurface::present_frame(uint32_t width, uint32_t height) {
	if (!current_buffer_ || !surface_)
		return;

	wl_surface_set_buffer_scale(surface_, buffer_scale_);
	wl_surface_attach(surface_, current_buffer_->buffer(), 0, 0);
	wl_surface_damage(surface_, 0, 0, static_cast<int32_t>(width),
					  static_cast<int32_t>(height));
	wl_surface_commit(surface_);
	current_buffer_->mark_busy();
	current_buffer_ = nullptr;
}

} // namespace mangosu::wayland
