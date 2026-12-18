#ifdef _WIN32

#include "win32/hook_display.h"
#include "win32/hook_panel_surface.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>

namespace mangosu::win32 {
namespace {

std::wstring wide_from_utf8(const std::string &text) {
	if (text.empty())
		return {};
	int count = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
	if (count <= 0)
		return {};
	std::wstring wide(static_cast<size_t>(count), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, wide.data(), count);
	if (!wide.empty() && wide.back() == L'\0')
		wide.pop_back();
	return wide;
}

std::string utf8_from_wide(std::wstring_view text) {
	if (text.empty())
		return {};
	int count = WideCharToMultiByte(CP_UTF8, 0, text.data(),
									static_cast<int>(text.size()), nullptr, 0,
									nullptr, nullptr);
	if (count <= 0)
		return {};
	std::string out(static_cast<size_t>(count), '\0');
	WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
						out.data(), count, nullptr, nullptr);
	return out;
}

} // namespace

HookDisplay::~HookDisplay() { destroy(); }

bool HookDisplay::connect(std::string &error) {
	game_client_width_ = GetSystemMetrics(SM_CXSCREEN);
	game_client_height_ = GetSystemMetrics(SM_CYSCREEN);
	update_game_window();
	update_focus_state();
	(void)error;
	return true;
}

void HookDisplay::destroy() {
	panels_.clear();
	if (shared_.active())
		publish();
	shared_.close();
}

int HookDisplay::fd() const { return -1; }
bool HookDisplay::flush() { return true; }

bool HookDisplay::dispatch() {
	MSG message;
	while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
		if (message.message == WM_QUIT)
			return false;
		TranslateMessage(&message);
		DispatchMessageW(&message);
	}
	return true;
}

void HookDisplay::dispatch_pending() { dispatch(); }

void HookDisplay::tick() {
	if (!has_game_window())
		update_game_window();
	update_game_geometry();
	update_focus_state();
}

void HookDisplay::wake() {}

bool HookDisplay::game_focused() const {
	return game_focused_ && has_game_window();
}

std::unique_ptr<platform::PanelSurface>
HookDisplay::create_panel_surface(const std::string &name_space) {
	auto panel = std::make_unique<HookPanelSurface>(*this, name_space);
	register_panel(panel.get());
	return panel;
}

void HookDisplay::register_panel(HookPanelSurface *panel) {
	panels_.push_back(panel);
}

void HookDisplay::unregister_panel(HookPanelSurface *panel) {
	std::erase(panels_, panel);
}

std::string HookDisplay::lowercase(std::string value) {
	std::transform(value.begin(), value.end(), value.begin(),
				   [](unsigned char character) {
					   return static_cast<char>(std::tolower(character));
				   });
	return value;
}

std::string HookDisplay::window_title(HWND hwnd) {
	wchar_t buffer[512];
	int length = GetWindowTextW(hwnd, buffer, 512);
	if (length <= 0)
		return {};
	return utf8_from_wide(
		std::wstring_view(buffer, static_cast<size_t>(length)));
}

std::string HookDisplay::process_name(HWND hwnd) {
	DWORD pid = 0;
	GetWindowThreadProcessId(hwnd, &pid);
	if (pid == 0)
		return {};
	HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
	if (!process)
		return {};
	wchar_t buffer[MAX_PATH];
	DWORD size = MAX_PATH;
	std::string name;
	if (QueryFullProcessImageNameW(process, 0, buffer, &size) && size > 0) {
		std::filesystem::path path(std::wstring_view(buffer, size));
		name = utf8_from_wide(path.filename().wstring());
	}
	CloseHandle(process);
	return name;
}

bool HookDisplay::is_game_window(HWND hwnd) const {
	if (!hwnd || !IsWindow(hwnd))
		return false;
	if (GetWindow(hwnd, GW_OWNER) != nullptr)
		return false;
	if (!IsWindowVisible(hwnd))
		return false;

	const std::string process = lowercase(process_name(hwnd));
	if (process == "osu!.exe" || process == "osu!lazer.exe" ||
		process == "osu!stable.exe")
		return true;

	const std::string title = lowercase(window_title(hwnd));
	if (process.find("osu") != std::string::npos)
		return title.find("osu") != std::string::npos;
	return false;
}

bool HookDisplay::refresh_game_window(HWND candidate) {
	if (!is_game_window(candidate))
		return false;
	game_window_ = candidate;
	return true;
}

static BOOL CALLBACK enum_game_windows_proc(HWND hwnd, LPARAM lparam) {
	auto *self = reinterpret_cast<HookDisplay *>(lparam);
	if (self->refresh_game_window(hwnd))
		return FALSE;
	return TRUE;
}

void HookDisplay::update_game_window() {
	HWND previous = game_window_;
	game_window_ = nullptr;

	HWND foreground = GetForegroundWindow();
	if (foreground && refresh_game_window(GetAncestor(foreground, GA_ROOT))) {
		// matched
	} else {
		EnumWindows(enum_game_windows_proc, reinterpret_cast<LPARAM>(this));
	}

	if (game_window_ != previous) {
		update_game_geometry();
		if (game_output_changed)
			game_output_changed();
		dirty_ = true;
	}
}

void HookDisplay::update_game_geometry() {
	if (!game_window_ || !IsWindow(game_window_)) {
		if (has_game_window()) {
			game_window_ = nullptr;
			if (game_output_changed)
				game_output_changed();
			dirty_ = true;
		}
		return;
	}

	RECT client{};
	POINT origin{0, 0};
	if (!GetClientRect(game_window_, &client))
		return;
	if (!ClientToScreen(game_window_, &origin))
		return;

	int width = std::max<long>(1, client.right - client.left);
	int height = std::max<long>(1, client.bottom - client.top);
	bool changed = origin.x != game_client_origin_.x ||
				   origin.y != game_client_origin_.y ||
				   width != game_client_width_ || height != game_client_height_;
	game_client_origin_ = origin;
	game_client_width_ = width;
	game_client_height_ = height;
	if (changed) {
		if (output_changed)
			output_changed();
		dirty_ = true;
	}
}

void HookDisplay::update_focus_state() {
	bool focused = false;
	HWND foreground = GetForegroundWindow();
	if (foreground)
		foreground = GetAncestor(foreground, GA_ROOT);
	if (game_window_ && foreground == game_window_)
		focused = true;
	else if (!game_window_ && foreground && is_game_window(foreground))
		focused = true;

	if (focused != game_focused_) {
		game_focused_ = focused;
		if (focus_changed)
			focus_changed();
		dirty_ = true;
	}
}

bool HookDisplay::ensure_mapping(std::string &error) {
	if (shared_.active())
		return true;
	return shared_.open(ipc::shared_overlay_total_size(), error);
}

void HookDisplay::publish() {
	std::string error;
	if (!ensure_mapping(error)) {
		std::fprintf(stderr, "mangosu: hook overlay: %s\n", error.c_str());
		return;
	}
	if (!shared_.active())
		return;

	auto *header = static_cast<ipc::ShmOverlayHeader *>(shared_.data());
	// mark frame as being written (odd sequence)
	const std::uint32_t next = (sequence_ + 2u) | 1u;
	header->sequence = next;
	header->producer_pid = static_cast<std::uint32_t>(GetCurrentProcessId());
	header->producer_tick_ms = static_cast<std::uint64_t>(GetTickCount64());

	std::memset(header->panels, 0, sizeof(header->panels));
	header->magic = ipc::kSharedOverlayMagic;
	header->version = ipc::kSharedOverlayVersion;
	header->panel_count = static_cast<std::uint32_t>(
		std::min<std::size_t>(panels_.size(), ipc::kMaxPanels));
	header->game_client_x = game_client_origin_.x;
	header->game_client_y = game_client_origin_.y;
	header->game_client_width = static_cast<std::uint32_t>(game_client_width_);
	header->game_client_height =
		static_cast<std::uint32_t>(game_client_height_);
	header->focused = game_focused_ ? 1u : 0u;

	for (std::size_t i = 0; i < header->panel_count; i++) {
		const HookPanelSurface *panel = panels_[i];
		ipc::ShmPanelHeader &out = header->panels[i];
		std::memset(out.name, 0, sizeof(out.name));
		std::snprintf(out.name, sizeof(out.name), "%s", panel->name().c_str());
		out.left = panel->left();
		out.top = panel->top();
		out.width = panel->width();
		out.height = panel->height();
		out.stride = panel->stride();
		out.visible = panel->visible() ? 1u : 0u;
		out.max_width = ipc::kPanelSlotMaxWidth;
		out.max_height = ipc::kPanelSlotMaxHeight;
		out.data_offset = static_cast<std::uint32_t>(
			sizeof(ipc::ShmOverlayHeader) + (i * ipc::kPanelSlotBytes));
		out.data_size = static_cast<std::uint32_t>(panel->pixel_bytes());

		if (out.data_offset + out.data_size <= shared_.size() &&
			panel->pixels()) {
			std::memcpy(static_cast<std::uint8_t *>(shared_.data()) +
							out.data_offset,
						panel->pixels(), panel->pixel_bytes());
		}
	}

	// publish completed frame (even sequence)
	sequence_ = next + 1u;
	header->producer_tick_ms = static_cast<std::uint64_t>(GetTickCount64());
	header->sequence = sequence_;
	dirty_ = false;
}

} // namespace mangosu::win32

#endif
