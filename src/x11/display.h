#ifndef MANGOSU_X11_DISPLAY_H
#define MANGOSU_X11_DISPLAY_H

#include "platform/display.h"
#include <X11/Xlib.h>
#include <X11/extensions/Xrandr.h>
#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

namespace mangosu::x11 {

struct Monitor {
	int x = 0;
	int y = 0;
	int width = 0;
	int height = 0;
	int scale = 1;
	std::string name;
	RROutput output = None;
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
	void dispatch_pending() override;
	void tick() override;

	bool game_focused() const override;

	std::unique_ptr<platform::PanelSurface>
	create_panel_surface(const std::string &name_space) override;

	::Display *xdisplay() const { return display_; }
	Window root() const { return root_; }
	int screen() const { return screen_; }
	Visual *visual() const { return visual_; }
	int depth() const { return depth_; }
	Colormap colormap() const { return colormap_; }
	bool has_argb() const { return has_argb_; }

	const Monitor *game_monitor() const;
	int default_scale() const;
	int default_screen_width() const;
	int default_screen_height() const;

	struct GameWindow {
		int x = 0;
		int y = 0;
		int width = 0;
		int height = 0;
		bool present = false;
		bool active = false;
	};

	GameWindow game_window() const { return game_window_; }

	void register_window(Window window, std::function<void()> on_expose);
	void unregister_window(Window window);

  private:
	struct Client {
		Window window = None;
		std::string title;
		std::string app_id;
		std::string instance;
		bool active = false;
		int x = 0;
		int y = 0;
		int width = 0;
		int height = 0;
	};

	bool init_visual(std::string &error);
	void init_atoms();
	void refresh_monitors();
	void update_game_state();
	bool refresh_clients();
	bool is_game_client(const Client &client) const;
	Client read_client(Window window, Window active) const;
	std::string read_window_title(Window window) const;
	void read_window_class(Window window, std::string &instance,
						   std::string &app_id) const;
	Window read_active_window() const;
	void read_window_geometry(Window window, int &x, int &y, int &width,
							  int &height) const;
	const Monitor *monitor_for_window(int x, int y, int width,
									  int height) const;
	void handle_property_notify(const XPropertyEvent &event);
	void set_tracked_window(Window window);
	bool window_minimized(Window window) const;

	::Display *display_ = nullptr;
	Window root_ = None;
	int screen_ = 0;
	Visual *visual_ = nullptr;
	int depth_ = 0;
	Colormap colormap_ = None;
	bool has_argb_ = false;

	Atom atom_net_active_window_ = None;
	Atom atom_net_client_list_ = None;
	Atom atom_net_client_list_stacking_ = None;
	Atom atom_net_wm_name_ = None;
	Atom atom_utf8_string_ = None;
	Atom atom_wm_name_ = None;
	Atom atom_net_wm_pid_ = None;

	std::vector<Monitor> monitors_;
	std::vector<Client> clients_;
	Monitor game_monitor_{};
	bool has_game_monitor_ = false;
	bool last_game_focused_ = true;
	bool have_toplevel_info_ = false;
	GameWindow game_window_{};
	Window tracked_window_ = None;
	int randr_event_base_ = 0;
	int randr_error_base_ = 0;
	bool has_randr_ = false;
	std::unordered_map<Window, std::function<void()>> panel_callbacks_;
	std::chrono::steady_clock::time_point next_poll_{};
};

} // namespace mangosu::x11

#endif
