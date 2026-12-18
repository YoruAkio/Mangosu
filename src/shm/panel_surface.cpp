#include "shm/panel_surface.h"
#include "shm/display.h"
#include <algorithm>

namespace mangosu::shm {

PanelSurface::PanelSurface(std::string name_space, Display &display)
	: name_(std::move(name_space)), display_(display) {
	display_.register_surface(this);
}

PanelSurface::~PanelSurface() { display_.unregister_surface(this); }

void PanelSurface::set_screen(int width, int height, int scale) {
	screen_width_ = std::max(width, 1);
	screen_height_ = std::max(height, 1);
	scale_ = std::max(scale, 1);
}

bool PanelSurface::sync(uint32_t width, uint32_t height, int left, int top,
						uint32_t &configured_width,
						uint32_t &configured_height) {
	width_ = std::max(width, 1u);
	height_ = std::max(height, 1u);
	left_ = left;
	top_ = top;
	configured_width = width_;
	configured_height = height_;
	return true;
}

cairo_t *PanelSurface::begin_frame(int pixel_width, int pixel_height,
								   int /*scale*/) {
	if (!buffer_ || buffer_->width() != pixel_width ||
		buffer_->height() != pixel_height) {
		buffer_ =
			std::make_unique<platform::CairoBuffer>(pixel_width, pixel_height);
	}
	if (!buffer_ || !buffer_->valid())
		return nullptr;
	return buffer_->cairo();
}

void PanelSurface::present_frame(uint32_t width, uint32_t height) {
	width_ = std::max(width, 1u);
	height_ = std::max(height, 1u);
	visible_ = buffer_ && buffer_->valid() && width_ > 1 && height_ > 1;
	if (buffer_ && buffer_->valid())
		cairo_surface_flush(buffer_->surface());
}

PanelSnapshot PanelSurface::snapshot() const {
	PanelSnapshot snapshot;
	snapshot.visible = visible_ && buffer_ && buffer_->valid();
	snapshot.x = left_;
	snapshot.y = top_;
	if (buffer_ && buffer_->valid()) {
		snapshot.width = static_cast<uint32_t>(buffer_->width());
		snapshot.height = static_cast<uint32_t>(buffer_->height());
		snapshot.stride = static_cast<uint32_t>(buffer_->stride());
		snapshot.data = buffer_->data();
	}
	return snapshot;
}

} // namespace mangosu::shm
