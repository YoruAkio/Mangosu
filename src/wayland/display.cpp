#include "wayland/display.h"
#include "wayland/panel_surface.h"
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstring>

namespace mangosu::wayland {
namespace {

constexpr int kFallbackWidth = 1920;
constexpr int kFallbackHeight = 1080;

const wl_output_listener output_listener = {
	.geometry = [](void *, wl_output *, int32_t, int32_t, int32_t, int32_t,
				   int32_t, const char *, const char *, int32_t) {},
	.mode =
		[](void *data, wl_output *, uint32_t, int32_t width, int32_t height,
		   int32_t) {
			auto *output = static_cast<Output *>(data);
			output->width = width;
			output->height = height;
			output->owner->notify_output_changed();
		},
	.done = [](void *, wl_output *) {},
	.scale =
		[](void *data, wl_output *, int32_t factor) {
			auto *output = static_cast<Output *>(data);
			output->scale = std::max(factor, 1);
			output->owner->notify_output_changed();
		},
};

int logical_size(int pixels, int scale) {
	if (pixels <= 0)
		return 0;
	return pixels / std::max(scale, 1);
}

std::string lowercase(std::string value) {
	std::transform(value.begin(), value.end(), value.begin(),
				   [](unsigned char character) {
					   return static_cast<char>(std::tolower(character));
				   });
	return value;
}

} // namespace

Display::~Display() { destroy(); }

bool Display::connect(std::string &error) {
	display_ = wl_display_connect(nullptr);
	if (!display_) {
		error = "unable to connect to the wayland compositor";
		return false;
	}

	registry_ = wl_display_get_registry(display_);
	static const wl_registry_listener registry_listener = {
		.global = handle_global,
		.global_remove = handle_global_remove,
	};
	wl_registry_add_listener(registry_, &registry_listener, this);
	wl_display_roundtrip(display_);
	wl_display_roundtrip(display_);
	update_game_output();

	if (!compositor_ || !shm_ || !layer_shell_) {
		error = "compositor is missing wlr-layer-shell support";
		return false;
	}
	return true;
}

void Display::destroy() {
	for (auto &toplevel : toplevels_) {
		if (toplevel->handle)
			zwlr_foreign_toplevel_handle_v1_destroy(toplevel->handle);
	}
	toplevels_.clear();
	if (toplevel_manager_) {
		zwlr_foreign_toplevel_manager_v1_destroy(toplevel_manager_);
		toplevel_manager_ = nullptr;
	}

	for (Output *output : outputs_) {
		if (output->handle)
			wl_output_destroy(output->handle);
		delete output;
	}
	outputs_.clear();

	if (layer_shell_) {
		zwlr_layer_shell_v1_destroy(layer_shell_);
		layer_shell_ = nullptr;
	}
	if (shm_) {
		wl_shm_destroy(shm_);
		shm_ = nullptr;
	}
	if (compositor_) {
		wl_compositor_destroy(compositor_);
		compositor_ = nullptr;
	}
	if (registry_) {
		wl_registry_destroy(registry_);
		registry_ = nullptr;
	}
	if (display_) {
		wl_display_disconnect(display_);
		display_ = nullptr;
	}
}

int Display::fd() const { return display_ ? wl_display_get_fd(display_) : -1; }

bool Display::flush() {
	if (!display_)
		return false;
	if (wl_display_flush(display_) == -1 && errno != EAGAIN) {
		std::fprintf(stderr, "mangosu: wayland flush failed: %s\n",
					 std::strerror(errno));
		return false;
	}
	return true;
}

bool Display::dispatch() {
	if (!display_)
		return false;
	if (wl_display_dispatch(display_) == -1) {
		std::fprintf(stderr, "mangosu: wayland dispatch failed: %s\n",
					 std::strerror(errno));
		return false;
	}
	return true;
}

void Display::handle_global(void *data, wl_registry *registry, uint32_t name,
							const char *interface, uint32_t version) {
	auto *display = static_cast<Display *>(data);
	if (std::strcmp(interface, wl_compositor_interface.name) == 0) {
		display->compositor_ = static_cast<wl_compositor *>(wl_registry_bind(
			registry, name, &wl_compositor_interface, std::min(version, 4u)));
	} else if (std::strcmp(interface, wl_shm_interface.name) == 0) {
		display->shm_ = static_cast<wl_shm *>(
			wl_registry_bind(registry, name, &wl_shm_interface, 1));
	} else if (std::strcmp(interface, zwlr_layer_shell_v1_interface.name) ==
			   0) {
		display->layer_shell_ = static_cast<zwlr_layer_shell_v1 *>(
			wl_registry_bind(registry, name, &zwlr_layer_shell_v1_interface,
							 std::min(version, 4u)));
	} else if (std::strcmp(interface,
						   zwlr_foreign_toplevel_manager_v1_interface.name) ==
			   0) {
		display->toplevel_manager_ =
			static_cast<zwlr_foreign_toplevel_manager_v1 *>(wl_registry_bind(
				registry, name, &zwlr_foreign_toplevel_manager_v1_interface,
				std::min(version, 3u)));
		static const zwlr_foreign_toplevel_manager_v1_listener listener = {
			.toplevel =
				[](void *data, zwlr_foreign_toplevel_manager_v1 *,
				   zwlr_foreign_toplevel_handle_v1 *handle) {
					static_cast<Display *>(data)->add_toplevel(handle);
				},
			.finished =
				[](void *data, zwlr_foreign_toplevel_manager_v1 *) {
					static_cast<Display *>(data)->clear_toplevels();
				},
		};
		zwlr_foreign_toplevel_manager_v1_add_listener(
			display->toplevel_manager_, &listener, display);
	} else if (std::strcmp(interface, wl_output_interface.name) == 0) {
		display->add_output(registry, name, version);
	}
}

void Display::handle_global_remove(void *data, wl_registry *, uint32_t name) {
	static_cast<Display *>(data)->remove_output(name);
}

void Display::add_output(wl_registry *registry, uint32_t name,
						 uint32_t version) {
	auto *output = new Output;
	output->owner = this;
	output->name = name;
	output->handle = static_cast<wl_output *>(wl_registry_bind(
		registry, name, &wl_output_interface, std::min(version, 3u)));
	wl_output_add_listener(output->handle, &output_listener, output);
	outputs_.push_back(output);
}

void Display::remove_output(uint32_t name) {
	auto it = std::find_if(
		outputs_.begin(), outputs_.end(),
		[name](const Output *output) { return output->name == name; });
	if (it == outputs_.end())
		return;
	wl_output *handle = (*it)->handle;
	for (auto &toplevel : toplevels_)
		std::erase(toplevel->outputs, handle);
	wl_output_destroy(handle);
	delete *it;
	outputs_.erase(it);
	notify_output_changed();
	update_game_output();
}

void Display::notify_output_changed() {
	if (output_changed)
		output_changed();
}

bool Display::is_game_toplevel(const ForeignToplevel &toplevel) {
	std::string app_id = lowercase(toplevel.app_id);
	std::string title = lowercase(toplevel.title);

	// osu can appear as a gamescope window, a wine window, or a native
	// wayland toplevel depending on how it was launched
	if (app_id.rfind("osu", 0) == 0)
		return true;
	if (app_id == "gamescope" || app_id.find("wine") != std::string::npos)
		return title.find("osu") != std::string::npos;
	if (app_id.empty())
		return title.find("osu!") != std::string::npos;
	return false;
}

bool Display::game_focused() const {
	// no toplevel data means we cannot tell, so keep the overlay visible
	if (!toplevel_manager_ || toplevels_.empty())
		return true;

	bool found = false;
	for (const auto &toplevel : toplevels_) {
		if (!is_game_toplevel(*toplevel))
			continue;

		found = true;
		if (toplevel->activated)
			return true;
	}
	return !found;
}

void Display::update_game_output() {
	// follow the active osu toplevel, falling back to any osu window that
	// reports an output
	wl_output *target = nullptr;
	for (const auto &toplevel : toplevels_) {
		if (!is_game_toplevel(*toplevel) || toplevel->outputs.empty())
			continue;
		if (toplevel->activated) {
			target = toplevel->outputs.front();
			break;
		}
		if (!target)
			target = toplevel->outputs.front();
	}

	if (target == game_output_)
		return;
	game_output_ = target;
	if (game_output_changed)
		game_output_changed();
}

void Display::add_toplevel(zwlr_foreign_toplevel_handle_v1 *handle) {
	auto toplevel = std::make_unique<ForeignToplevel>();
	toplevel->owner = this;
	toplevel->handle = handle;

	static const zwlr_foreign_toplevel_handle_v1_listener listener = {
		.title =
			[](void *data, zwlr_foreign_toplevel_handle_v1 *,
			   const char *title) {
				auto *toplevel = static_cast<ForeignToplevel *>(data);
				toplevel->title = title ? title : "";
			},
		.app_id =
			[](void *data, zwlr_foreign_toplevel_handle_v1 *,
			   const char *app_id) {
				auto *toplevel = static_cast<ForeignToplevel *>(data);
				toplevel->app_id = app_id ? app_id : "";
			},
		.output_enter =
			[](void *data, zwlr_foreign_toplevel_handle_v1 *,
			   wl_output *output) {
				auto *toplevel = static_cast<ForeignToplevel *>(data);
				if (std::find(toplevel->outputs.begin(),
							  toplevel->outputs.end(),
							  output) == toplevel->outputs.end()) {
					toplevel->outputs.push_back(output);
				}
			},
		.output_leave =
			[](void *data, zwlr_foreign_toplevel_handle_v1 *,
			   wl_output *output) {
				auto *toplevel = static_cast<ForeignToplevel *>(data);
				std::erase(toplevel->outputs, output);
			},
		.state =
			[](void *data, zwlr_foreign_toplevel_handle_v1 *,
			   wl_array *states) {
				auto *toplevel = static_cast<ForeignToplevel *>(data);
				toplevel->activated = false;
				auto *values = static_cast<uint32_t *>(states->data);
				for (size_t index = 0; index < states->size / sizeof(uint32_t);
					 index++) {
					if (values[index] ==
						ZWLR_FOREIGN_TOPLEVEL_HANDLE_V1_STATE_ACTIVATED) {
						toplevel->activated = true;
						break;
					}
				}
			},
		.done =
			[](void *data, zwlr_foreign_toplevel_handle_v1 *) {
				auto *toplevel = static_cast<ForeignToplevel *>(data);
				toplevel->owner->update_game_output();
				toplevel->owner->notify_focus_changed();
			},
		.closed =
			[](void *data, zwlr_foreign_toplevel_handle_v1 *) {
				auto *toplevel = static_cast<ForeignToplevel *>(data);
				toplevel->owner->remove_toplevel(toplevel);
			},
		.parent = [](void *, zwlr_foreign_toplevel_handle_v1 *,
					 zwlr_foreign_toplevel_handle_v1 *) {},
	};
	zwlr_foreign_toplevel_handle_v1_add_listener(handle, &listener,
												 toplevel.get());
	toplevels_.push_back(std::move(toplevel));
}

void Display::remove_toplevel(ForeignToplevel *toplevel) {
	auto position = std::find_if(
		toplevels_.begin(), toplevels_.end(),
		[toplevel](const std::unique_ptr<ForeignToplevel> &candidate) {
			return candidate.get() == toplevel;
		});
	if (position == toplevels_.end())
		return;
	if ((*position)->handle)
		zwlr_foreign_toplevel_handle_v1_destroy((*position)->handle);
	toplevels_.erase(position);
	update_game_output();
	notify_focus_changed();
}

void Display::clear_toplevels() {
	if (toplevel_manager_) {
		zwlr_foreign_toplevel_manager_v1_destroy(toplevel_manager_);
		toplevel_manager_ = nullptr;
	}
	for (auto &toplevel : toplevels_) {
		if (toplevel->handle)
			zwlr_foreign_toplevel_handle_v1_destroy(toplevel->handle);
	}
	toplevels_.clear();
	update_game_output();
	notify_focus_changed();
}

void Display::notify_focus_changed() {
	bool focused = game_focused();
	if (focused == last_game_focused_)
		return;
	last_game_focused_ = focused;
	if (focus_changed)
		focus_changed();
}

int Display::scale_of(wl_output *output) const {
	for (const Output *candidate : outputs_) {
		if (candidate->handle == output)
			return std::max(candidate->scale, 1);
	}
	return default_scale();
}

int Display::screen_width_of(wl_output *output) const {
	for (const Output *candidate : outputs_) {
		if (candidate->handle == output) {
			int width = logical_size(candidate->width, candidate->scale);
			return width > 0 ? width : kFallbackWidth;
		}
	}
	return default_screen_width();
}

int Display::screen_height_of(wl_output *output) const {
	for (const Output *candidate : outputs_) {
		if (candidate->handle == output) {
			int height = logical_size(candidate->height, candidate->scale);
			return height > 0 ? height : kFallbackHeight;
		}
	}
	return default_screen_height();
}

int Display::default_scale() const {
	if (outputs_.empty())
		return 1;
	return std::max(outputs_.front()->scale, 1);
}

int Display::default_screen_width() const {
	if (outputs_.empty())
		return kFallbackWidth;
	int width = logical_size(outputs_.front()->width, outputs_.front()->scale);
	return width > 0 ? width : kFallbackWidth;
}

int Display::default_screen_height() const {
	if (outputs_.empty())
		return kFallbackHeight;
	int height =
		logical_size(outputs_.front()->height, outputs_.front()->scale);
	return height > 0 ? height : kFallbackHeight;
}

std::unique_ptr<platform::PanelSurface>
Display::create_panel_surface(const std::string &name_space) {
	return std::make_unique<PanelSurface>(*this, name_space);
}

} // namespace mangosu::wayland
