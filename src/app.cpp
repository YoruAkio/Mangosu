#include "app.h"
#include "render/fonts.h"
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <poll.h>

namespace mangosu {
namespace {

volatile std::sig_atomic_t stop_requested = 0;

void handle_signal(int) { stop_requested = 1; }

} // namespace

Application::Application(Config config)
	: config_(std::move(config)), theme_(Theme::from_config(config_)),
	  tosu_(config_.url) {}

Application::~Application() {
	stats_.reset();
	now_playing_.reset();
	display_.destroy();
}

int Application::run() {
	std::signal(SIGINT, handle_signal);
	std::signal(SIGTERM, handle_signal);

	if (!initialize())
		return 1;

	event_loop();
	return 0;
}

bool Application::initialize() {
	render::load_bundled_fonts();

	std::string error;
	if (!display_.connect(error)) {
		std::fprintf(stderr, "mangosu: %s\n", error.c_str());
		return false;
	}

	now_playing_ =
		std::make_unique<NowPlayingPanel>(display_, theme_, config_.margin);
	stats_ = std::make_unique<StatsPanel>(display_, theme_, config_.margin,
										  config_.position);
	display_.output_changed = [this] {
		if (now_playing_)
			now_playing_->mark_dirty();
		if (stats_)
			stats_->mark_dirty();
	};
	return true;
}

void Application::apply_state(const GameState &state) {
	now_playing_->set_state(state);
	stats_->set_state(state);
}

void Application::render_panels() {
	if (now_playing_->dirty())
		now_playing_->render();
	if (stats_->dirty())
		stats_->render();
	if (stats_->animating())
		stats_->mark_dirty();
}

void Application::event_loop() {
	using Clock = std::chrono::steady_clock;
	auto frame_interval = [this] {
		return stats_->animating() ? std::chrono::milliseconds(16)
								   : std::chrono::milliseconds(33);
	};

	auto last_render = Clock::now() - frame_interval();
	auto any_dirty = [this] {
		return now_playing_->dirty() || stats_->dirty();
	};

	while (!stop_requested) {
		if (!display_.flush())
			break;

		struct pollfd descriptors[2];
		int count = 0;
		descriptors[count++] = {
			.fd = display_.fd(), .events = POLLIN, .revents = 0};
		int socket_fd = tosu_.fd();
		if (socket_fd >= 0) {
			descriptors[count++] = {
				.fd = socket_fd, .events = tosu_.events(), .revents = 0};
		}

		int timeout = 200;
		auto now = Clock::now();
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
		} else if (!tosu_.connected()) {
			timeout = std::clamp(tosu_.retry_in_ms(), 0, 200);
		}

		int ready = poll(descriptors, count, timeout);
		if (ready < 0) {
			if (errno == EINTR)
				continue;
			std::fprintf(stderr, "mangosu: poll failed: %s\n",
						 std::strerror(errno));
			break;
		}

		if (descriptors[0].revents & (POLLHUP | POLLERR))
			break;

		if (tosu_.update()) {
			const GameState &state = tosu_.state();
			if (!has_state_ || !(state == state_)) {
				state_ = state;
				has_state_ = true;
				apply_state(state_);
			}
		}

		if (descriptors[0].revents & POLLIN) {
			if (!display_.dispatch())
				break;
		}

		now = Clock::now();
		if (any_dirty() && now - last_render >= frame_interval()) {
			render_panels();
			last_render = now;
		}

		if (now_playing_->closed() || stats_->closed())
			break;
	}
}

} // namespace mangosu
