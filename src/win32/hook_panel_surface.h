#ifndef MANGOSU_WIN32_HOOK_PANEL_SURFACE_H
#define MANGOSU_WIN32_HOOK_PANEL_SURFACE_H

#ifdef _WIN32

#include "platform/panel_surface.h"
#include <cairo/cairo.h>
#include <cstdint>
#include <string>
#include <vector>

namespace mangosu::win32 {

class HookDisplay;

class HookPanelSurface : public platform::PanelSurface {
  public:
	HookPanelSurface(HookDisplay &display, std::string name_space);
	~HookPanelSurface() override;
	HookPanelSurface(const HookPanelSurface &) = delete;
	HookPanelSurface &operator=(const HookPanelSurface &) = delete;

	bool valid() const override { return true; }
	bool closed() const override { return false; }
	int scale() const override;
	int screen_width() const override;
	int screen_height() const override;

	bool sync(std::uint32_t width, std::uint32_t height, int left, int top,
			  std::uint32_t &configured_width,
			  std::uint32_t &configured_height) override;
	cairo_t *begin_frame(int pixel_width, int pixel_height, int scale) override;
	void present_frame(std::uint32_t width, std::uint32_t height) override;

	const std::string &name() const { return name_space_; }
	int left() const { return left_; }
	int top() const { return top_; }
	std::uint32_t width() const {
		return static_cast<std::uint32_t>(pixel_width_);
	}
	std::uint32_t height() const {
		return static_cast<std::uint32_t>(pixel_height_);
	}
	std::uint32_t stride() const { return static_cast<std::uint32_t>(stride_); }
	bool visible() const { return visible_; }
	const std::uint8_t *pixels() const { return pixels_.data(); }
	std::size_t pixel_bytes() const { return pixels_.size(); }

  private:
	HookDisplay &display_;
	std::string name_space_;
	int left_ = 0;
	int top_ = 0;
	int pixel_width_ = 0;
	int pixel_height_ = 0;
	int stride_ = 0;
	bool visible_ = false;
	std::vector<std::uint8_t> pixels_;
	cairo_surface_t *surface_ = nullptr;
	cairo_t *cairo_ = nullptr;
};

} // namespace mangosu::win32

#endif
#endif
