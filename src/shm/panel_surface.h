#ifndef MANGOSU_SHM_PANEL_SURFACE_H
#define MANGOSU_SHM_PANEL_SURFACE_H

#include "platform/cairo_buffer.h"
#include "platform/panel_surface.h"
#include <cstdint>
#include <memory>
#include <string>

namespace mangosu::shm {

class Display;

struct PanelSnapshot {
	bool visible = false;
	int32_t x = 0;
	int32_t y = 0;
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t stride = 0;
	const unsigned char *data = nullptr;
};

class PanelSurface : public platform::PanelSurface {
  public:
	PanelSurface(std::string name_space, Display &display);
	~PanelSurface() override;

	bool valid() const override { return true; }
	bool closed() const override { return false; }
	int scale() const override { return scale_; }
	int screen_width() const override { return screen_width_; }
	int screen_height() const override { return screen_height_; }

	void set_screen(int width, int height, int scale);

	bool sync(uint32_t width, uint32_t height, int left, int top,
			  uint32_t &configured_width, uint32_t &configured_height) override;
	cairo_t *begin_frame(int pixel_width, int pixel_height, int scale) override;
	void present_frame(uint32_t width, uint32_t height) override;

	PanelSnapshot snapshot() const;
	const std::string &name() const { return name_; }

  private:
	std::string name_;
	Display &display_;
	int screen_width_ = 1920;
	int screen_height_ = 1080;
	int scale_ = 1;
	int left_ = 0;
	int top_ = 0;
	uint32_t width_ = 1;
	uint32_t height_ = 1;
	bool visible_ = false;
	std::unique_ptr<platform::CairoBuffer> buffer_;
};

} // namespace mangosu::shm

#endif
