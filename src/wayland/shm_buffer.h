#ifndef MANGOSU_WAYLAND_SHM_BUFFER_H
#define MANGOSU_WAYLAND_SHM_BUFFER_H

#include <cairo/cairo.h>
#include <cstddef>
#include <wayland-client.h>

namespace mangosu::wayland {

class ShmBuffer {
  public:
	ShmBuffer(wl_shm *shm, int width, int height);
	~ShmBuffer();
	ShmBuffer(const ShmBuffer &) = delete;
	ShmBuffer &operator=(const ShmBuffer &) = delete;

	bool valid() const { return valid_; }
	bool busy() const { return busy_; }
	void mark_busy() { busy_ = true; }

	wl_buffer *buffer() const { return buffer_; }
	cairo_t *cairo() const { return cairo_; }
	int width() const { return width_; }
	int height() const { return height_; }

  private:
	static void handle_release(void *data, wl_buffer *buffer);

	wl_buffer *buffer_ = nullptr;
	cairo_surface_t *surface_ = nullptr;
	cairo_t *cairo_ = nullptr;
	void *data_ = nullptr;
	size_t size_ = 0;
	int width_ = 0;
	int height_ = 0;
	bool busy_ = false;
	bool valid_ = false;
};

} // namespace mangosu::wayland

#endif
