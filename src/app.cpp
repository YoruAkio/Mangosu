#include "app.h"
#include "ipc/shm_writer.h"
#include "platform/display.h"
#include "shm/display.h"
#ifdef MANGOSU_HAS_WAYLAND
#include "wayland/display.h"
#endif
#ifdef MANGOSU_HAS_X11
#include "x11/display.h"
#endif
#include "render/fonts.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <poll.h>
#include <utility>

namespace mangosu {
namespace {

volatile std::sig_atomic_t stop_requested = 0;

void handle_signal(int) { stop_requested = 1; }

} // namespace

Application::Application(Config config, CliOverrides overrides,
						 std::string config_path)
	: config_(std::move(config)), overrides_(std::move(overrides)),
	  config_path_(std::move(config_path)),
	  config_stamp_(file_stamp(config_path_)),
	  theme_(Theme::from_config(config_)),
	  tosu_(std::make_unique<tosu::Client>(config_.url)) {}

Application::~Application() {
	if (display_) {
		display_->focus_changed = nullptr;
		display_->game_output_changed = nullptr;
		display_->output_changed = nullptr;
	}
	mods_.reset();
	stats_.reset();
	now_playing_.reset();
	tosu_.reset();
	if (display_)
		display_->destroy();
	shm_display_ = nullptr;
	if (shm_writer_)
		shm_writer_->clear();
	shm_writer_.reset();
}

int Application::run() {
	std::signal(SIGINT, handle_signal);
	std::signal(SIGTERM, handle_signal);

	if (!initialize())
		return 1;

	event_loop();
	return 0;
}

bool Application::create_display(std::string &error) {
	if (config_.mode == "hook") {
		auto shm = std::make_unique<shm::Display>();
		shm_display_ = shm.get();
		display_ = std::move(shm);
		return true;
	}

	const std::string &backend = config_.backend;
	const char *wayland = std::getenv("WAYLAND_DISPLAY");
	const char *x11 = std::getenv("DISPLAY");

	auto make_wayland = [&]() -> std::unique_ptr<platform::Display> {
#ifdef MANGOSU_HAS_WAYLAND
		return std::make_unique<wayland::Display>();
#else
		return nullptr;
#endif
	};
	auto make_x11 = [&]() -> std::unique_ptr<platform::Display> {
#ifdef MANGOSU_HAS_X11
		return std::make_unique<x11::Display>();
#else
		return nullptr;
#endif
	};

	if (backend == "wayland") {
		display_ = make_wayland();
		if (!display_) {
			error = "wayland backend was not built into this binary";
			return false;
		}
		return true;
	}
	if (backend == "x11") {
		display_ = make_x11();
		if (!display_) {
			error = "x11 backend was not built into this binary";
			return false;
		}
		return true;
	}

	if (wayland && *wayland) {
		display_ = make_wayland();
		if (display_)
			return true;
	}
	if (x11 && *x11) {
		display_ = make_x11();
		if (display_)
			return true;
	}
	if (!display_)
		display_ = make_wayland();
	if (!display_)
		display_ = make_x11();
	if (!display_) {
		error = "no supported display backend is available";
		return false;
	}
	return true;
}

bool Application::initialize() {
	render::load_bundled_fonts();

	std::string error;
	if (!create_display(error)) {
		std::fprintf(stderr, "mangosu: %s\n", error.c_str());
		return false;
	}
	if (!display_->connect(error)) {
		std::fprintf(stderr, "mangosu: %s\n", error.c_str());
		return false;
	}
	if (config_.mode == "hook") {
		shm_writer_ = std::make_unique<ipc::ShmWriter>();
		if (!shm_writer_->open(error)) {
			std::fprintf(stderr, "mangosu: %s\n", error.c_str());
			return false;
		}
		std::fprintf(stderr, "mangosu: hook mode enabled (shared memory %s)\n",
					 MANGOSU_SHM_NAME);
	}

	now_playing_ = std::make_unique<NowPlayingPanel>(
		*display_, theme_, config_.margin, config_.now_playing.x,
		config_.now_playing.y);
	stats_ = std::make_unique<StatsPanel>(*display_, theme_, config_.hits,
										  config_.margin, config_.stats.x,
										  config_.stats.y);
	mods_ =
		std::make_unique<ModsPanel>(*display_, theme_, *stats_, config_.margin);
	display_->game_output_changed = [this] {
		if (!rebuild_panels())
			std::fprintf(stderr,
						 "mangosu: unable to move overlay to osu output\n");
	};
	display_->output_changed = [this] {
		if (now_playing_)
			now_playing_->mark_dirty();
		if (stats_)
			stats_->mark_dirty();
		if (mods_)
			mods_->mark_dirty();
	};
	display_->focus_changed = [this] {
		if (has_state_)
			apply_state(state_);
	};
	return true;
}

void Application::apply_state(const GameState &state) {
	// the string always_show form lists exactly which screens are visible;
	// false keeps the original gameplay-only behavior
	const AlwaysShowConfig &visibility = config_.always_show;
	bool visible = visibility.all || (visibility.menu && state.in_menu) ||
				   (visibility.song_select && state.in_song_select) ||
				   (visibility.result && state.in_result) ||
				   (visibility.playing && state.in_game);
	if (config_.hide_when_unfocused && display_ && !display_->game_focused())
		visible = false;

	static const GameState hidden_state;
	const GameState &display = visible ? state : hidden_state;
	now_playing_->set_state(display);
	stats_->set_state(display);
	mods_->set_state(display);
}

void Application::publish_shm() {
	if (!shm_writer_ || !shm_display_)
		return;
	std::vector<ipc::PanelPixels> panels;
	for (const auto &snapshot : shm_display_->snapshots()) {
		ipc::PanelPixels panel;
		panel.visible = snapshot.visible;
		panel.x = snapshot.x;
		panel.y = snapshot.y;
		panel.width = snapshot.width;
		panel.height = snapshot.height;
		panel.stride = snapshot.stride;
		panel.data = snapshot.data;
		panels.push_back(panel);
	}
	shm_writer_->publish(panels,
						 static_cast<uint32_t>(shm_display_->screen_width()),
						 static_cast<uint32_t>(shm_display_->screen_height()));
}

void Application::render_panels() {
	if (now_playing_->dirty())
		now_playing_->render();
	PanelPlacement before = stats_->placement();
	if (stats_->dirty())
		stats_->render();
	if (!(stats_->placement() == before))
		mods_->mark_dirty();
	if (mods_->dirty())
		mods_->render();
	if (stats_->animating())
		stats_->mark_dirty();
	if (mods_->animating())
		mods_->mark_dirty();
	publish_shm();
}

bool Application::rebuild_panels() {
	auto now_playing = std::make_unique<NowPlayingPanel>(
		*display_, theme_, config_.margin, config_.now_playing.x,
		config_.now_playing.y);
	auto stats = std::make_unique<StatsPanel>(*display_, theme_, config_.hits,
											  config_.margin, config_.stats.x,
											  config_.stats.y);
	auto mods =
		std::make_unique<ModsPanel>(*display_, theme_, *stats, config_.margin);
	if (now_playing->closed() || stats->closed() || mods->closed())
		return false;

	now_playing_ = std::move(now_playing);
	mods_ = std::move(mods);
	stats_ = std::move(stats);
	if (has_state_)
		apply_state(state_);
	return true;
}

void Application::check_config_reload() {
	ConfigStamp stamp = file_stamp(config_path_);
	if (!stamp.valid || stamp == config_stamp_)
		return;
	config_stamp_ = stamp;

	Config updated;
	std::string error;
	if (!read_config_file(config_path_, updated, error)) {
		std::fprintf(stderr, "mangosu: config reload failed: %s\n",
					 error.c_str());
		return;
	}
	apply_cli_overrides(updated, overrides_);
	sanitize_config(updated);
	if (updated == config_)
		return;

	bool url_changed = updated.url != config_.url;
	config_ = std::move(updated);
	theme_ = Theme::from_config(config_);
	if (!rebuild_panels()) {
		std::fprintf(stderr, "mangosu: unable to apply config\n");
		return;
	}
	if (url_changed) {
		tosu_ = std::make_unique<tosu::Client>(config_.url);
		has_state_ = false;
		state_ = {};
		apply_state(state_);
	}
	std::fprintf(stderr, "mangosu: reloaded config from %s\n",
				 config_path_.c_str());
}

void Application::event_loop() {
	using Clock = std::chrono::steady_clock;
	auto frame_interval = [this] {
		return stats_->animating() || mods_->animating()
				   ? std::chrono::milliseconds(16)
				   : std::chrono::milliseconds(33);
	};

	auto last_render = Clock::now() - frame_interval();
	auto any_dirty = [this] {
		return now_playing_->dirty() || stats_->dirty() || mods_->dirty();
	};
	auto next_config_check = Clock::now();

	while (!stop_requested) {
		auto now = Clock::now();
		if (now >= next_config_check) {
			check_config_reload();
			next_config_check = now + std::chrono::milliseconds(250);
		}

		if (!display_->flush())
			break;

		struct pollfd descriptors[2];
		int count = 0;
		int display_index = -1;
		if (display_->fd() >= 0) {
			display_index = count;
			descriptors[count++] = {
				.fd = display_->fd(), .events = POLLIN, .revents = 0};
		}
		int socket_fd = tosu_->fd();
		if (socket_fd >= 0) {
			descriptors[count++] = {
				.fd = socket_fd, .events = tosu_->events(), .revents = 0};
		}

		int timeout = 200;
		now = Clock::now();
		if (any_dirty()) {
			auto due = last_render + frame_interval();
			timeout =
				now >= due
					? 0
					: static_cast<int>(
						  std::chrono::duration_cast<std::chrono::milliseconds>(
							  due - now)
							  .count()) +
						  1;
		} else if (!tosu_->connected()) {
			timeout = std::clamp(tosu_->retry_in_ms(), 0, 200);
		}

		int ready = poll(descriptors, count, timeout);
		if (ready < 0) {
			if (errno == EINTR)
				continue;
			std::fprintf(stderr, "mangosu: poll failed: %s\n",
						 std::strerror(errno));
			break;
		}

		if (display_index >= 0 &&
			descriptors[display_index].revents & (POLLHUP | POLLERR))
			break;

		if (tosu_->update()) {
			const GameState &state = tosu_->state();
			if (!has_state_ || !(state == state_)) {
				state_ = state;
				has_state_ = true;
				apply_state(state_);
			}
		}

		if (display_->fd() >= 0) {
			if (descriptors[0].revents & POLLIN) {
				if (!display_->dispatch())
					break;
			} else {
				display_->dispatch_pending();
			}
			display_->tick();
			display_->dispatch_pending();
		} else {
			display_->tick();
		}

		now = Clock::now();
		if (any_dirty() && now - last_render >= frame_interval()) {
			render_panels();
			last_render = now;
		}

		if (now_playing_->closed() || stats_->closed() || mods_->closed())
			break;
	}
}

} // namespace mangosu
