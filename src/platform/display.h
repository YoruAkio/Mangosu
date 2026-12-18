#ifndef MANGOSU_PLATFORM_DISPLAY_H
#define MANGOSU_PLATFORM_DISPLAY_H

#include <functional>
#include <memory>
#include <string>

namespace mangosu::platform {

class PanelSurface;

class Display {
  public:
	virtual ~Display() = default;

	virtual bool connect(std::string &error) = 0;
	virtual void destroy() = 0;

	virtual int fd() const = 0;
	virtual bool flush() = 0;
	virtual bool dispatch() = 0;
	virtual void dispatch_pending() {}

	virtual bool game_focused() const = 0;

	// periodic hook for backends that need polling-style refresh
	virtual void tick() {}

	// wake the event loop from another thread (used by win32 backend)
	virtual void wake() {}

	// creates an overlay surface bound to the current game output
	virtual std::unique_ptr<PanelSurface>
	create_panel_surface(const std::string &name_space) = 0;

	std::function<void()> output_changed;
	std::function<void()> focus_changed;
	std::function<void()> game_output_changed;
};

} // namespace mangosu::platform

#endif
