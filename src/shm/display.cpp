#include "shm/display.h"
#include <algorithm>

namespace mangosu::shm {

Display::Display() = default;

Display::~Display() { destroy(); }

bool Display::connect(std::string & /*error*/) { return true; }

void Display::destroy() {
	std::scoped_lock lock(mutex_);
	surfaces_.clear();
}

void Display::set_screen_size(int width, int height) {
	std::scoped_lock lock(mutex_);
	screen_width_ = std::max(width, 1);
	screen_height_ = std::max(height, 1);
	for (auto *surface : surfaces_)
		surface->set_screen(screen_width_, screen_height_, scale_);
}

std::unique_ptr<platform::PanelSurface>
Display::create_panel_surface(const std::string &name_space) {
	auto surface = std::make_unique<PanelSurface>(name_space, *this);
	surface->set_screen(screen_width_, screen_height_, scale_);
	return surface;
}

std::vector<PanelSnapshot> Display::snapshots() const {
	std::scoped_lock lock(mutex_);
	std::vector<PanelSnapshot> result;
	result.reserve(surfaces_.size());
	for (const auto *surface : surfaces_)
		result.push_back(surface->snapshot());
	return result;
}

void Display::register_surface(PanelSurface *surface) {
	std::scoped_lock lock(mutex_);
	surfaces_.push_back(surface);
}

void Display::unregister_surface(PanelSurface *surface) {
	std::scoped_lock lock(mutex_);
	surfaces_.erase(std::remove(surfaces_.begin(), surfaces_.end(), surface),
					surfaces_.end());
}

} // namespace mangosu::shm
