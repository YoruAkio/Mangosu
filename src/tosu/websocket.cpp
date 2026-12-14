#include "tosu/websocket.h"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <netdb.h>
#include <poll.h>
#include <random>
#include <sys/socket.h>
#include <unistd.h>

namespace mangosu::tosu {
namespace {

constexpr size_t kMaxBuffered = 4 * 1024 * 1024;
constexpr size_t kMaxMessage = 4 * 1024 * 1024;
constexpr size_t kMaxHandshake = 32 * 1024;

uint32_t random_u32() {
	std::random_device device;
	return (static_cast<uint32_t>(device()) << 16) ^
		   static_cast<uint32_t>(device());
}

std::string base64(const unsigned char *data, size_t size) {
	static const char table[] =
		"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string out;
	out.reserve(((size + 2) / 3) * 4);
	for (size_t i = 0; i < size; i += 3) {
		uint32_t chunk = static_cast<uint32_t>(data[i]) << 16;
		if (i + 1 < size)
			chunk |= static_cast<uint32_t>(data[i + 1]) << 8;
		if (i + 2 < size)
			chunk |= static_cast<uint32_t>(data[i + 2]);
		out += table[(chunk >> 18) & 63];
		out += table[(chunk >> 12) & 63];
		out += i + 1 < size ? table[(chunk >> 6) & 63] : '=';
		out += i + 2 < size ? table[chunk & 63] : '=';
	}
	return out;
}

} // namespace

std::string Url::display() const { return host + ":" + port + resource; }

bool parse_url(const std::string &text, Url &url, std::string &error) {
	std::string rest = text;
	if (rest.rfind("ws://", 0) == 0) {
		rest.erase(0, 5);
	} else if (rest.rfind("http://", 0) == 0) {
		rest.erase(0, 7);
	} else if (rest.rfind("wss://", 0) == 0 || rest.rfind("https://", 0) == 0) {
		error = "tls connections are not supported";
		return false;
	}

	std::string resource = "/websocket/v2";
	size_t slash = rest.find('/');
	if (slash != std::string::npos) {
		resource = rest.substr(slash);
		rest.erase(slash);
	}

	std::string host;
	std::string port = "80";
	if (!rest.empty() && rest.front() == '[') {
		size_t close = rest.find(']');
		if (close == std::string::npos) {
			error = "invalid ipv6 address";
			return false;
		}
		host = rest.substr(1, close - 1);
		if (close + 1 < rest.size()) {
			if (rest[close + 1] != ':') {
				error = "invalid address";
				return false;
			}
			port = rest.substr(close + 2);
		}
	} else {
		size_t colon = rest.rfind(':');
		if (colon != std::string::npos) {
			host = rest.substr(0, colon);
			port = rest.substr(colon + 1);
		} else {
			host = rest;
		}
	}

	if (host.empty()) {
		error = "missing host";
		return false;
	}
	if (port.empty())
		port = "80";

	url.host = host;
	url.port = port;
	url.resource = resource.empty() ? "/" : resource;
	return true;
}

WebSocket::~WebSocket() { close(); }

void WebSocket::connect(const Url &url, MessageHandler handler) {
	close();
	on_message_ = std::move(handler);
	resource_ = url.resource;
	host_header_ = url.host + ":" + url.port;
	error_.clear();

	addrinfo hints{};
	hints.ai_family = AF_UNSPEC;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_protocol = IPPROTO_TCP;

	addrinfo *addresses = nullptr;
	int result =
		getaddrinfo(url.host.c_str(), url.port.c_str(), &hints, &addresses);
	if (result != 0) {
		fail(std::string("unable to resolve address: ") + gai_strerror(result));
		return;
	}

	std::string last_error = "unable to connect";
	for (addrinfo *address = addresses; address; address = address->ai_next) {
		int fd = socket(address->ai_family,
						address->ai_socktype | SOCK_NONBLOCK | SOCK_CLOEXEC,
						address->ai_protocol);
		if (fd < 0) {
			last_error = std::strerror(errno);
			continue;
		}

		if (::connect(fd, address->ai_addr, address->ai_addrlen) == 0 ||
			errno == EINPROGRESS) {
			fd_ = fd;
			break;
		}
		last_error = std::strerror(errno);
		::close(fd);
	}
	freeaddrinfo(addresses);

	if (fd_ < 0) {
		fail("unable to connect: " + last_error);
		return;
	}

	state_ = State::Connecting;
	state_since_ = std::chrono::steady_clock::now();
}

void WebSocket::update() {
	auto now = std::chrono::steady_clock::now();

	switch (state_) {
	case State::Idle:
		return;
	case State::Connecting: {
		if (now - state_since_ > std::chrono::seconds(10)) {
			fail("connect timed out");
			return;
		}
		pollfd descriptor{.fd = fd_, .events = POLLOUT, .revents = 0};
		int ready = poll(&descriptor, 1, 0);
		if (ready <= 0)
			return;

		int socket_error = 0;
		socklen_t length = sizeof(socket_error);
		if (getsockopt(fd_, SOL_SOCKET, SO_ERROR, &socket_error, &length) < 0) {
			fail(std::string("unable to check socket: ") +
				 std::strerror(errno));
			return;
		}
		if (socket_error != 0) {
			fail(std::string("connect failed: ") + std::strerror(socket_error));
			return;
		}

		send_handshake();
		state_ = State::Handshaking;
		state_since_ = now;
		[[fallthrough]];
	}
	case State::Handshaking: {
		if (!flush_output())
			return;
		if (now - state_since_ > std::chrono::seconds(5)) {
			fail("handshake timed out");
			return;
		}

		read_available();
		if (state_ != State::Handshaking)
			return;
		size_t end = in_.find("\r\n\r\n");
		if (end == std::string::npos) {
			if (in_.size() > kMaxHandshake)
				fail("handshake response is too large");
			return;
		}

		std::string headers = in_.substr(0, end);
		in_.erase(0, end + 4);
		if (headers.rfind("HTTP/1.1 101", 0) != 0 &&
			headers.rfind("HTTP/1.0 101", 0) != 0) {
			fail("websocket handshake rejected");
			return;
		}

		state_ = State::Open;
		state_since_ = now;
		[[fallthrough]];
	}
	case State::Open:
		if (!flush_output())
			return;
		read_available();
		if (state_ != State::Open)
			return;
		parse_frames();
		return;
	}
}

void WebSocket::close() {
	close_socket();
	state_ = State::Idle;
	in_.clear();
	out_.clear();
	fragments_.clear();
	fragmenting_ = false;
	on_message_ = nullptr;
}

std::string WebSocket::take_error() {
	std::string error = std::move(error_);
	error_.clear();
	return error;
}

short WebSocket::events() const {
	switch (state_) {
	case State::Connecting:
	case State::Handshaking:
		return POLLIN | POLLOUT;
	case State::Open:
		return POLLIN | (out_.empty() ? 0 : POLLOUT);
	default:
		return 0;
	}
}

void WebSocket::fail(std::string reason) {
	close_socket();
	state_ = State::Idle;
	error_ = std::move(reason);
	in_.clear();
	out_.clear();
	fragments_.clear();
	fragmenting_ = false;
}

void WebSocket::close_socket() {
	if (fd_ >= 0) {
		::close(fd_);
		fd_ = -1;
	}
}

bool WebSocket::flush_output() {
	while (!out_.empty()) {
		ssize_t written = send(fd_, out_.data(), out_.size(), MSG_NOSIGNAL);
		if (written > 0) {
			out_.erase(0, static_cast<size_t>(written));
			continue;
		}
		if (written < 0 && errno == EINTR)
			continue;
		if (written < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
			return true;
		fail(std::string("send failed: ") + std::strerror(errno));
		return false;
	}
	return true;
}

void WebSocket::read_available() {
	char buffer[65536];
	while (fd_ >= 0) {
		ssize_t received = recv(fd_, buffer, sizeof(buffer), 0);
		if (received > 0) {
			in_.append(buffer, static_cast<size_t>(received));
			if (in_.size() > kMaxBuffered) {
				fail("server sent too much data");
				return;
			}
			continue;
		}
		if (received == 0) {
			fail("connection closed by tosu");
			return;
		}
		if (errno == EINTR)
			continue;
		if (errno == EAGAIN || errno == EWOULDBLOCK)
			return;
		fail(std::string("receive failed: ") + std::strerror(errno));
		return;
	}
}

void WebSocket::parse_frames() {
	while (state_ == State::Open) {
		if (in_.size() < 2)
			return;

		uint8_t first = static_cast<uint8_t>(in_[0]);
		uint8_t second = static_cast<uint8_t>(in_[1]);
		bool fin = (first & 0x80) != 0;
		uint8_t opcode = first & 0x0F;
		bool masked = (second & 0x80) != 0;
		uint64_t length = second & 0x7F;
		size_t offset = 2;

		if (length == 126) {
			if (in_.size() < 4)
				return;
			length =
				(static_cast<uint64_t>(static_cast<uint8_t>(in_[2])) << 8) |
				static_cast<uint8_t>(in_[3]);
			offset = 4;
		} else if (length == 127) {
			if (in_.size() < 10)
				return;
			length = 0;
			for (size_t i = 0; i < 8; i++)
				length = (length << 8) | static_cast<uint8_t>(in_[2 + i]);
			offset = 10;
		}

		if (length > kMaxMessage) {
			fail("server frame is too large");
			return;
		}

		unsigned char mask[4] = {};
		if (masked) {
			if (in_.size() < offset + 4)
				return;
			for (size_t i = 0; i < 4; i++)
				mask[i] = static_cast<unsigned char>(in_[offset + i]);
			offset += 4;
		}

		if (in_.size() < offset + length)
			return;

		std::string payload = in_.substr(offset, static_cast<size_t>(length));
		in_.erase(0, offset + static_cast<size_t>(length));
		if (masked) {
			for (size_t i = 0; i < payload.size(); i++)
				payload[i] = static_cast<char>(
					static_cast<unsigned char>(payload[i]) ^ mask[i % 4]);
		}

		handle_frame(fin, opcode, std::move(payload));
	}
}

void WebSocket::handle_frame(bool fin, uint8_t opcode, std::string payload) {
	switch (opcode) {
	case 0x1:
		if (fin) {
			if (on_message_)
				on_message_(payload);
		} else {
			fragments_ = std::move(payload);
			fragmenting_ = true;
		}
		break;
	case 0x0:
		if (!fragmenting_) {
			fail("unexpected continuation frame");
			return;
		}
		fragments_ += payload;
		if (fragments_.size() > kMaxMessage) {
			fail("server message is too large");
			return;
		}
		if (fin) {
			fragmenting_ = false;
			std::string message = std::move(fragments_);
			fragments_.clear();
			if (on_message_)
				on_message_(message);
		}
		break;
	case 0x8:
		fail("connection closed by tosu");
		break;
	case 0x9:
		send_frame(0xA, payload);
		break;
	default:
		break;
	}
}

void WebSocket::send_frame(uint8_t opcode, std::string_view payload) {
	if (state_ != State::Open)
		return;

	unsigned char header[14] = {};
	size_t header_size = 0;
	size_t length = payload.size();
	header[0] = static_cast<unsigned char>(0x80 | opcode);
	if (length < 126) {
		header[1] = static_cast<unsigned char>(0x80 | length);
		header_size = 2;
	} else if (length <= 0xFFFF) {
		header[1] = 0x80 | 126;
		header[2] = static_cast<unsigned char>(length >> 8);
		header[3] = static_cast<unsigned char>(length & 0xFF);
		header_size = 4;
	} else {
		header[1] = 0x80 | 127;
		for (size_t i = 0; i < 8; i++)
			header[2 + i] = static_cast<unsigned char>(
				static_cast<uint64_t>(length) >> (8 * (7 - i)));
		header_size = 10;
	}

	unsigned char mask[4];
	uint32_t mask_bits = random_u32();
	for (size_t i = 0; i < 4; i++)
		mask[i] = static_cast<unsigned char>(mask_bits >> (8 * i));

	std::string frame;
	frame.reserve(header_size + 4 + payload.size());
	frame.append(reinterpret_cast<const char *>(header), header_size);
	frame.append(reinterpret_cast<const char *>(mask), 4);
	for (size_t i = 0; i < payload.size(); i++)
		frame += static_cast<char>(static_cast<unsigned char>(payload[i]) ^
								   mask[i % 4]);

	out_ += frame;
	flush_output();
}

void WebSocket::send_handshake() {
	unsigned char key[16];
	uint32_t bits = random_u32();
	for (size_t i = 0; i < 8; i++)
		key[i] = static_cast<unsigned char>(bits >> (8 * i));
	bits = random_u32();
	for (size_t i = 0; i < 8; i++)
		key[8 + i] = static_cast<unsigned char>(bits >> (8 * i));

	out_ += "GET " + resource_ + " HTTP/1.1\r\n";
	out_ += "Host: " + host_header_ + "\r\n";
	out_ += "Upgrade: websocket\r\n";
	out_ += "Connection: Upgrade\r\n";
	out_ += "Sec-WebSocket-Key: " + base64(key, sizeof(key)) + "\r\n";
	out_ += "Sec-WebSocket-Version: 13\r\n\r\n";
}

} // namespace mangosu::tosu
