#ifndef MANGOSU_SHM_DISPLAY_H
#define MANGOSU_SHM_DISPLAY_H

#include "platform/display.h"
#include "shm/panel_surface.h"
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace mangosu::shm {

class Display : public platform::Display {
  public:
	Display();
	~Display() override;

	bool connect(std::string &error) override;
	void destroy() override;

	int fd() const override { return -1; }
	bool flush() override { return true; }
	bool dispatch() override { return true; }
	void dispatch_pending() override {}
	void tick() override {}

	bool game_focused() const override { return true; }

	std::unique_ptr<platform::PanelSurface>
	create_panel_surface(const std::string &name_space) override;

	std::vector<PanelSnapshot> snapshots() const;
	int screen_width() const { return screen_width_; }
	int screen_height() const { return screen_height_; }
	int scale() const { return scale_; }

	void set_screen_size(int width, int height);
	void register_surface(PanelSurface *surface);
	void unregister_surface(PanelSurface *surface);

  private:
	mutable std::mutex mutex_;
	std::vector<PanelSurface *> surfaces_;
	int screen_width_ = 1920;
	int screen_height_ = 1080;
	int scale_ = 1;
};

} // namespace mangosu::shm

#endif
