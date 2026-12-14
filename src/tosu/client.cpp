#include "tosu/client.h"
#include "tosu/payload.h"
#include <algorithm>
#include <cstdio>
#include <utility>

namespace mangosu::tosu {

Client::Client(std::string url) : url_text_(std::move(url)) {
	std::string error;
	url_valid_ = parse_url(url_text_, url_, error);
	if (!url_valid_)
		std::fprintf(stderr, "mangosu: invalid tosu address '%s': %s\n",
					 url_text_.c_str(), error.c_str());
}

bool Client::update() {
	auto now = Clock::now();

	if (url_valid_ && socket_.idle() && now >= retry_at_) {
		socket_.connect(url_, [this](std::string_view message) {
			handle_message(message);
		});
	}

	socket_.update();

	std::string error = socket_.take_error();
	if (!error.empty()) {
		connected_ = false;
		if (now - last_error_log_ >= std::chrono::seconds(10)) {
			std::fprintf(stderr, "mangosu: tosu: %s\n", error.c_str());
			last_error_log_ = now;
		}
		retry_at_ = now + std::chrono::milliseconds(backoff_ms_);
		backoff_ms_ = std::min(backoff_ms_ * 2, 5000);
	}

	if (!connected_ && socket_.connected()) {
		connected_ = true;
		backoff_ms_ = 500;
		std::fprintf(stderr, "mangosu: connected to %s\n",
					 url_.display().c_str());
	}

	bool ready = state_ready_;
	state_ready_ = false;
	return ready;
}

void Client::handle_message(std::string_view message) {
	if (message == last_message_)
		return;
	last_message_.assign(message);

	auto parsed = parse_payload(message);
	if (!parsed) {
		auto now = Clock::now();
		if (now - last_parse_error_log_ >= std::chrono::seconds(10)) {
			std::fprintf(stderr, "mangosu: ignoring invalid tosu payload\n");
			last_parse_error_log_ = now;
		}
		return;
	}
	state_ = std::move(*parsed);
	state_ready_ = true;
}

int Client::retry_in_ms() const {
	if (!url_valid_ || connected_)
		return 200;
	auto now = Clock::now();
	if (now >= retry_at_)
		return 0;
	auto remaining =
		std::chrono::duration_cast<std::chrono::milliseconds>(retry_at_ - now);
	return static_cast<int>(remaining.count());
}

} // namespace mangosu::tosu
