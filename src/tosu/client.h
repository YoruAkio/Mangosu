#ifndef MANGOSU_TOSU_CLIENT_H
#define MANGOSU_TOSU_CLIENT_H

#include "tosu/game_state.h"
#include "tosu/websocket.h"
#include <chrono>
#include <string>

namespace mangosu::tosu {

class Client {
  public:
	explicit Client(std::string url);

	bool update();
	const GameState &state() const { return state_; }
	bool connected() const { return connected_; }
	WebSocket::NativeSocket fd() const { return socket_.fd(); }
	short events() const { return socket_.events(); }
	int retry_in_ms() const;
	void wait(int timeout_ms) const { socket_.wait(timeout_ms); }
	static constexpr WebSocket::NativeSocket invalid_socket =
		WebSocket::invalid_socket;

  private:
	using Clock = std::chrono::steady_clock;

	void handle_message(std::string_view message);

	std::string url_text_;
	Url url_;
	bool url_valid_ = false;
	WebSocket socket_;
	std::string last_message_;
	GameState state_;
	bool state_ready_ = false;
	bool connected_ = false;
	int backoff_ms_ = 500;
	Clock::time_point retry_at_{};
	Clock::time_point last_error_log_{};
	Clock::time_point last_parse_error_log_{};
};

} // namespace mangosu::tosu

#endif
