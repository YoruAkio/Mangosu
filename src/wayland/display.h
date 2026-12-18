#ifndef MANGOSU_WAYLAND_DISPLAY_H
#define MANGOSU_WAYLAND_DISPLAY_H

#include "platform/display.h"
#include "wlr-foreign-toplevel-management-unstable-v1-client-protocol.h"
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include <memory>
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

class Display : public platform::Display {
  public:
	Display() = default;
	~Display() override;
	Display(const Display &) = delete;
	Display &operator=(const Display &) = delete;

	bool connect(std::string &error) override;
	void destroy() override;

	int fd() const override;
	bool flush() override;
	bool dispatch() override;

	wl_compositor *compositor() const { return compositor_; }
	wl_shm *shm() const { return shm_; }
	zwlr_layer_shell_v1 *layer_shell() const { return layer_shell_; }

	int scale_of(wl_output *output) const;
	int screen_width_of(wl_output *output) const;
	int screen_height_of(wl_output *output) const;
	int default_scale() const;
	int default_screen_width() const;
	int default_screen_height() const;

	wl_output *game_output() const { return game_output_; }
	bool game_focused() const override;

	std::unique_ptr<platform::PanelSurface>
	create_panel_surface(const std::string &name_space) override;

	void notify_output_changed();

  private:
	struct ForeignToplevel {
		Display *owner = nullptr;
		zwlr_foreign_toplevel_handle_v1 *handle = nullptr;
		std::string title;
		std::string app_id;
		std::vector<wl_output *> outputs;
		bool activated = false;
	};

	static void handle_global(void *data, wl_registry *registry, uint32_t name,
							  const char *interface, uint32_t version);
	static void handle_global_remove(void *data, wl_registry *registry,
									 uint32_t name);
	void add_output(wl_registry *registry, uint32_t name, uint32_t version);
	void remove_output(uint32_t name);
	void add_toplevel(zwlr_foreign_toplevel_handle_v1 *handle);
	void remove_toplevel(ForeignToplevel *toplevel);
	void clear_toplevels();
	static bool is_game_toplevel(const ForeignToplevel &toplevel);
	void update_game_output();
	void notify_focus_changed();

	wl_display *display_ = nullptr;
	wl_registry *registry_ = nullptr;
	wl_compositor *compositor_ = nullptr;
	wl_shm *shm_ = nullptr;
	zwlr_layer_shell_v1 *layer_shell_ = nullptr;
	zwlr_foreign_toplevel_manager_v1 *toplevel_manager_ = nullptr;
	std::vector<Output *> outputs_;
	std::vector<std::unique_ptr<ForeignToplevel>> toplevels_;
	wl_output *game_output_ = nullptr;
	bool last_game_focused_ = true;
};

} // namespace mangosu::wayland

#endif
