#ifdef _WIN32

#include "win32/hook_panel_surface.h"
#include "ipc/shared_overlay.h"
#include "win32/hook_display.h"
#include <algorithm>
#include <cstring>

namespace mangosu::win32 {

HookPanelSurface::HookPanelSurface(HookDisplay &display, std::string name_space)
	: display_(display), name_space_(std::move(name_space)) {}

HookPanelSurface::~HookPanelSurface() {
	display_.unregister_panel(this);
	if (cairo_)
		cairo_destroy(cairo_);
	if (surface_)
		cairo_surface_destroy(surface_);
}

int HookPanelSurface::scale() const { return 1; }
int HookPanelSurface::screen_width() const {
	return display_.game_client_width();
}
int HookPanelSurface::screen_height() const {
	return display_.game_client_height();
}

bool HookPanelSurface::sync(std::uint32_t width, std::uint32_t height, int left,
							int top, std::uint32_t &configured_width,
							std::uint32_t &configured_height) {
	left_ = left;
	top_ = top;
	configured_width = std::max<std::uint32_t>(1, width);
	configured_height = std::max<std::uint32_t>(1, height);
	return true;
}

cairo_t *HookPanelSurface::begin_frame(int pixel_width, int pixel_height,
									   int /*scale*/) {
	const int w = std::max(
		1, std::min(pixel_width, static_cast<int>(ipc::kPanelSlotMaxWidth)));
	const int h = std::max(
		1, std::min(pixel_height, static_cast<int>(ipc::kPanelSlotMaxHeight)));
	const int stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, w);
	const std::size_t size =
		static_cast<std::size_t>(stride) * static_cast<std::size_t>(h);

	if (!cairo_ || w != pixel_width_ || h != pixel_height_ ||
		stride != stride_) {
		if (cairo_) {
			cairo_destroy(cairo_);
			cairo_ = nullptr;
		}
		if (surface_) {
			cairo_surface_destroy(surface_);
			surface_ = nullptr;
		}
		pixels_.assign(size, 0);
		stride_ = stride;
		pixel_width_ = w;
		pixel_height_ = h;
		surface_ = cairo_image_surface_create_for_data(
			pixels_.data(), CAIRO_FORMAT_ARGB32, w, h, stride_);
		if (cairo_surface_status(surface_) != CAIRO_STATUS_SUCCESS)
			return nullptr;
		cairo_ = cairo_create(surface_);
		if (cairo_status(cairo_) != CAIRO_STATUS_SUCCESS)
			return nullptr;
	} else {
		std::fill(pixels_.begin(), pixels_.end(), 0);
	}

	return cairo_;
}

void HookPanelSurface::present_frame(std::uint32_t width,
									 std::uint32_t height) {
	visible_ = width > 1 && height > 1;
	if (surface_)
		cairo_surface_flush(surface_);
	display_.publish();
}

} // namespace mangosu::win32

#endif
