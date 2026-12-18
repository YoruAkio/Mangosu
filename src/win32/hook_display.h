#ifndef MANGOSU_WIN32_HOOK_DISPLAY_H
#define MANGOSU_WIN32_HOOK_DISPLAY_H

#ifdef _WIN32

#include "ipc/shared_memory.h"
#include "platform/display.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace mangosu::win32 {

class HookPanelSurface;

class HookDisplay : public platform::Display {
  public:
	HookDisplay() = default;
	~HookDisplay() override;

	bool connect(std::string &error) override;
	void destroy() override;

	int fd() const override;
	bool flush() override;
	bool dispatch() override;
	void dispatch_pending() override;
	void tick() override;
	void wake() override;

	bool game_focused() const override;

	std::unique_ptr<platform::PanelSurface>
	create_panel_surface(const std::string &name_space) override;

	void register_panel(HookPanelSurface *panel);
	void unregister_panel(HookPanelSurface *panel);

	POINT game_client_origin() const { return game_client_origin_; }
	int game_client_width() const { return game_client_width_; }
	int game_client_height() const { return game_client_height_; }
	bool has_game_window() const { return game_window_ != nullptr; }
	HWND game_window() const { return game_window_; }

	void publish();
	bool refresh_game_window(HWND candidate);

  private:
	bool ensure_mapping(std::string &error);
	void update_game_window();
	bool is_game_window(HWND hwnd) const;
	static std::string window_title(HWND hwnd);
	static std::string process_name(HWND hwnd);
	static std::string lowercase(std::string value);
	void update_game_geometry();
	void update_focus_state();

	ipc::SharedOverlayWriter shared_;
	std::vector<HookPanelSurface *> panels_;
	HWND game_window_ = nullptr;
	bool game_focused_ = false;
	POINT game_client_origin_{};
	int game_client_width_ = 1920;
	int game_client_height_ = 1080;
	std::uint32_t sequence_ = 0;
	bool dirty_ = true;
};

} // namespace mangosu::win32

#endif
#endif
