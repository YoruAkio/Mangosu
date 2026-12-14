#ifndef MANGOSU_WAYLAND_DISPLAY_H
#define MANGOSU_WAYLAND_DISPLAY_H

#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include <functional>
#include <string>
#include <vector>
#include <wayland-client.h>

namespace mangosu::wayland {

class Display;

struct Output {
	wl_output *handle = nullptr;
	Display *owner = nullptr;
	uint32_t name = 0;
	int scale = 1;
	int width = 0;
	int height = 0;
};

class Display {
  public:
	Display() = default;
	~Display();
	Display(const Display &) = delete;
	Display &operator=(const Display &) = delete;

	bool connect(std::string &error);
	void destroy();

	int fd() const;
	bool flush();
	bool dispatch();

	wl_compositor *compositor() const { return compositor_; }
	wl_shm *shm() const { return shm_; }
	zwlr_layer_shell_v1 *layer_shell() const { return layer_shell_; }

	int scale_of(wl_output *output) const;
	int screen_width_of(wl_output *output) const;
	int screen_height_of(wl_output *output) const;
	int default_scale() const;
	int default_screen_width() const;
	int default_screen_height() const;

	std::function<void()> output_changed;
	void notify_output_changed();

  private:
	static void handle_global(void *data, wl_registry *registry, uint32_t name,
							  const char *interface, uint32_t version);
	static void handle_global_remove(void *data, wl_registry *registry,
									 uint32_t name);
	void add_output(wl_registry *registry, uint32_t name, uint32_t version);
	void remove_output(uint32_t name);

	wl_display *display_ = nullptr;
	wl_registry *registry_ = nullptr;
	wl_compositor *compositor_ = nullptr;
	wl_shm *shm_ = nullptr;
	zwlr_layer_shell_v1 *layer_shell_ = nullptr;
	std::vector<Output *> outputs_;
};

} // namespace mangosu::wayland

#endif
