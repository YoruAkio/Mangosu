#ifndef MANGOSU_WIN32_DISPLAY_H
#define MANGOSU_WIN32_DISPLAY_H

#ifdef _WIN32

#include "platform/display.h"
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace mangosu::win32 {

class PanelSurface;

struct Monitor {
	RECT bounds{};
	int width = 0;
	int height = 0;
	int scale = 1;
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

	HWND message_window() const { return message_window_; }
	void request_frame();
	void wake() override { request_frame(); }
	UINT wake_message() const { return wake_message_; }

	const Monitor &game_monitor() const { return game_monitor_; }
	bool has_game_window() const { return game_window_ != nullptr; }
	HWND game_window() const { return game_window_; }
	POINT game_client_origin() const { return game_client_origin_; }
	int game_client_width() const { return game_client_width_; }
	int game_client_height() const { return game_client_height_; }

	void register_panel(HWND hwnd, PanelSurface *panel);
	void unregister_panel(HWND hwnd);

	bool refresh_game_window(HWND candidate);

  private:
	static LRESULT CALLBACK window_proc(HWND hwnd, UINT message, WPARAM wparam,
										LPARAM lparam);
	static void CALLBACK win_event_proc(HWINEVENTHOOK hook, DWORD event,
										HWND hwnd, LONG object, LONG child,
										DWORD event_thread, DWORD event_time);

	LRESULT handle_message(HWND hwnd, UINT message, WPARAM wparam,
						   LPARAM lparam);
	void handle_win_event(DWORD event, HWND hwnd);

	bool ensure_message_window(std::string &error);
	bool install_hooks(std::string &error);
	void uninstall_hooks();
	void update_game_window();
	bool is_game_window(HWND hwnd) const;
	static std::string window_title(HWND hwnd);
	static std::string window_class(HWND hwnd);
	static std::string process_name(HWND hwnd);
	static std::string lowercase(std::string value);
	void update_game_geometry();
	void update_focus_state();
	void notify_panels_output_changed();
	void notify_panels_dirty();

	HINSTANCE instance_ = nullptr;
	HWND message_window_ = nullptr;
	HWINEVENTHOOK foreground_hook_ = nullptr;
	HWINEVENTHOOK location_hook_ = nullptr;
	HWND game_window_ = nullptr;
	bool game_focused_ = false;
	POINT game_client_origin_{};
	int game_client_width_ = 1920;
	int game_client_height_ = 1080;
	Monitor game_monitor_{};
	UINT wake_message_ = WM_APP + 1;
	std::unordered_map<HWND, PanelSurface *> panels_;
	bool dirty_frame_ = false;
};

} // namespace mangosu::win32

#endif
#endif
