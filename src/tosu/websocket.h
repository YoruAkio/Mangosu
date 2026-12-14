#ifndef MANGOSU_TOSU_WEBSOCKET_H
#define MANGOSU_TOSU_WEBSOCKET_H

#include <chrono>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

namespace mangosu::tosu {

struct Url {
	std::string host;
	std::string port;
	std::string resource;

	std::string display() const;
};

bool parse_url(const std::string &text, Url &url, std::string &error);

class WebSocket {
  public:
	using MessageHandler = std::function<void(std::string_view)>;

	WebSocket() = default;
	~WebSocket();
	WebSocket(const WebSocket &) = delete;
	WebSocket &operator=(const WebSocket &) = delete;

	void connect(const Url &url, MessageHandler handler);
	void update();
	void close();

	bool connected() const { return state_ == State::Open; }
	bool idle() const { return state_ == State::Idle; }
	int fd() const { return fd_; }
	short events() const;

	std::string take_error();

  private:
	enum class State { Idle, Connecting, Handshaking, Open };

	void fail(std::string reason);
	void close_socket();
	bool flush_output();
	void read_available();
	void parse_frames();
	void handle_frame(bool fin, uint8_t opcode, std::string payload);
	void send_frame(uint8_t opcode, std::string_view payload);
	void send_handshake();

	std::string resource_;
	std::string host_header_;
	State state_ = State::Idle;
	int fd_ = -1;
	std::string in_;
	std::string out_;
	std::string fragments_;
	bool fragmenting_ = false;
	std::string error_;
	MessageHandler on_message_;
	std::chrono::steady_clock::time_point state_since_{};
};

} // namespace mangosu::tosu

#endif
