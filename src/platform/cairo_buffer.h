#ifndef MANGOSU_PLATFORM_CAIRO_BUFFER_H
#define MANGOSU_PLATFORM_CAIRO_BUFFER_H

#include <cairo/cairo.h>
#include <cstddef>

namespace mangosu::platform {

class CairoBuffer {
  public:
	CairoBuffer(int width, int height);
	~CairoBuffer();
	CairoBuffer(const CairoBuffer &) = delete;
	CairoBuffer &operator=(const CairoBuffer &) = delete;

	bool valid() const { return valid_; }
	bool busy() const { return busy_; }
	void mark_busy() { busy_ = true; }
	void mark_idle() { busy_ = false; }

	cairo_t *cairo() const { return cairo_; }
	cairo_surface_t *surface() const { return surface_; }
	unsigned char *data() const { return data_; }
	int width() const { return width_; }
	int height() const { return height_; }
	int stride() const { return stride_; }
	size_t size() const { return size_; }

  private:
	cairo_surface_t *surface_ = nullptr;
	cairo_t *cairo_ = nullptr;
	unsigned char *data_ = nullptr;
	size_t size_ = 0;
	int width_ = 0;
	int height_ = 0;
	int stride_ = 0;
	bool busy_ = false;
	bool valid_ = false;
};

} // namespace mangosu::platform

#endif
