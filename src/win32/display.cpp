#ifdef _WIN32

#include "win32/display.h"
#include "win32/panel_surface.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <filesystem>
#include <string>
#include <string_view>

namespace mangosu::win32 {
namespace {

constexpr wchar_t kMessageClass[] = L"mangosu-message";
HWND g_message_window = nullptr;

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

Display::~Display() { destroy(); }

bool Display::connect(std::string &error) {
	instance_ = GetModuleHandleW(nullptr);
	game_monitor_.width = GetSystemMetrics(SM_CXSCREEN);
	game_monitor_.height = GetSystemMetrics(SM_CYSCREEN);
	game_monitor_.bounds =
		RECT{0, 0, game_monitor_.width, game_monitor_.height};
	game_monitor_.scale = 1;

	if (!ensure_message_window(error))
		return false;
	if (!install_hooks(error)) {
		destroy();
		return false;
	}

	update_game_window();
	update_focus_state();
	return true;
}

void Display::destroy() {
	uninstall_hooks();
	panels_.clear();
	if (message_window_) {
		if (g_message_window == message_window_)
			g_message_window = nullptr;
		DestroyWindow(message_window_);
		message_window_ = nullptr;
	}
}

int Display::fd() const { return -1; }

bool Display::flush() { return true; }

bool Display::dispatch() {
	MSG message;
	while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
		if (message.message == WM_QUIT)
			return false;
		TranslateMessage(&message);
		DispatchMessageW(&message);
	}
	return true;
}

void Display::dispatch_pending() { dispatch(); }

void Display::tick() {
	if (!has_game_window())
		update_game_window();
	update_game_geometry();
	update_focus_state();
}

bool Display::game_focused() const {
	return game_focused_ && has_game_window();
}

std::unique_ptr<platform::PanelSurface>
Display::create_panel_surface(const std::string &name_space) {
	return std::make_unique<PanelSurface>(*this, name_space);
}

void Display::request_frame() {
	if (message_window_)
		PostMessageW(message_window_, wake_message_, 0, 0);
}

void Display::register_panel(HWND hwnd, PanelSurface *panel) {
	panels_[hwnd] = panel;
}

void Display::unregister_panel(HWND hwnd) { panels_.erase(hwnd); }

bool Display::ensure_message_window(std::string &error) {
	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.lpfnWndProc = &Display::window_proc;
	wc.hInstance = instance_;
	wc.lpszClassName = kMessageClass;

	// ignore "class already exists" from previous runs in-process
	RegisterClassExW(&wc);

	message_window_ =
		CreateWindowExW(0, kMessageClass, L"mangosu", 0, 0, 0, 0, 0,
						HWND_MESSAGE, nullptr, instance_, this);
	if (!message_window_) {
		error = "unable to create message window";
		return false;
	}
	SetWindowLongPtrW(message_window_, GWLP_USERDATA,
					  reinterpret_cast<LONG_PTR>(this));
	g_message_window = message_window_;
	return true;
}

bool Display::install_hooks(std::string &error) {
	foreground_hook_ =
		SetWinEventHook(EVENT_SYSTEM_FOREGROUND, EVENT_SYSTEM_FOREGROUND,
						nullptr, &Display::win_event_proc, 0, 0,
						WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
	location_hook_ = SetWinEventHook(
		EVENT_OBJECT_LOCATIONCHANGE, EVENT_OBJECT_LOCATIONCHANGE, nullptr,
		&Display::win_event_proc, 0, 0,
		WINEVENT_OUTOFCONTEXT | WINEVENT_SKIPOWNPROCESS);
	if (!foreground_hook_ || !location_hook_) {
		error = "unable to install win32 event hooks";
		return false;
	}
	return true;
}

void Display::uninstall_hooks() {
	if (foreground_hook_) {
		UnhookWinEvent(foreground_hook_);
		foreground_hook_ = nullptr;
	}
	if (location_hook_) {
		UnhookWinEvent(location_hook_);
		location_hook_ = nullptr;
	}
}

void CALLBACK Display::win_event_proc(HWINEVENTHOOK, DWORD event, HWND hwnd,
									  LONG object, LONG, DWORD, DWORD) {
	if (object != OBJID_WINDOW || !hwnd)
		return;
	HWND msg = g_message_window;
	if (!msg)
		return;
	auto *display =
		reinterpret_cast<Display *>(GetWindowLongPtrW(msg, GWLP_USERDATA));
	if (display)
		display->handle_win_event(event, hwnd);
}

LRESULT CALLBACK Display::window_proc(HWND hwnd, UINT message, WPARAM wparam,
									  LPARAM lparam) {
	auto *self =
		reinterpret_cast<Display *>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
	if (message == WM_NCCREATE) {
		auto *create = reinterpret_cast<CREATESTRUCTW *>(lparam);
		self = static_cast<Display *>(create->lpCreateParams);
		SetWindowLongPtrW(hwnd, GWLP_USERDATA,
						  reinterpret_cast<LONG_PTR>(self));
	}
	if (self)
		return self->handle_message(hwnd, message, wparam, lparam);
	return DefWindowProcW(hwnd, message, wparam, lparam);
}

LRESULT Display::handle_message(HWND hwnd, UINT message, WPARAM wparam,
								LPARAM lparam) {
	if (message == wake_message_) {
		if (output_changed)
			output_changed();
		return 0;
	}
	if (message == WM_TIMER && wparam == 1) {
		if (output_changed)
			output_changed();
		return 0;
	}
	return DefWindowProcW(hwnd, message, wparam, lparam);
}

void Display::handle_win_event(DWORD event, HWND hwnd) {
	if (event == EVENT_SYSTEM_FOREGROUND) {
		update_game_window();
		update_focus_state();
		return;
	}

	if (event == EVENT_OBJECT_LOCATIONCHANGE) {
		HWND root = GetAncestor(hwnd, GA_ROOT);
		if (root == game_window_ || hwnd == game_window_)
			update_game_geometry();
		else if (!has_game_window())
			update_game_window();
	}
}

std::string Display::lowercase(std::string value) {
	std::transform(value.begin(), value.end(), value.begin(),
				   [](unsigned char character) {
					   return static_cast<char>(std::tolower(character));
				   });
	return value;
}

std::string Display::window_title(HWND hwnd) {
	wchar_t buffer[512];
	int length = GetWindowTextW(hwnd, buffer, 512);
	if (length <= 0)
		return {};
	return utf8_from_wide(
		std::wstring_view(buffer, static_cast<size_t>(length)));
}

std::string Display::window_class(HWND hwnd) {
	wchar_t buffer[256];
	int length = GetClassNameW(hwnd, buffer, 256);
	if (length <= 0)
		return {};
	return utf8_from_wide(
		std::wstring_view(buffer, static_cast<size_t>(length)));
}

std::string Display::process_name(HWND hwnd) {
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

bool Display::is_game_window(HWND hwnd) const {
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
	if (title.find("osu!") != std::string::npos)
		return true;
	return false;
}

bool Display::refresh_game_window(HWND candidate) {
	if (!is_game_window(candidate))
		return false;
	game_window_ = candidate;
	return true;
}

static BOOL CALLBACK enum_game_windows_proc(HWND hwnd, LPARAM lparam) {
	auto *self = reinterpret_cast<Display *>(lparam);
	if (self->refresh_game_window(hwnd))
		return FALSE;
	return TRUE;
}

void Display::update_game_window() {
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
	}
}

void Display::update_game_geometry() {
	if (!game_window_ || !IsWindow(game_window_)) {
		if (has_game_window()) {
			game_window_ = nullptr;
			if (game_output_changed)
				game_output_changed();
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
	game_monitor_.width = width;
	game_monitor_.height = height;
	game_monitor_.bounds =
		RECT{origin.x, origin.y, origin.x + width, origin.y + height};

	HMONITOR monitor =
		MonitorFromWindow(game_window_, MONITOR_DEFAULTTONEAREST);
	if (monitor) {
		UINT dpi_x = 96;
		UINT dpi_y = 96;
		// best-effort DPI; not required for external overlay positioning
		game_monitor_.scale = 1;
		(void)dpi_x;
		(void)dpi_y;
	}

	if (changed) {
		notify_panels_output_changed();
		if (output_changed)
			output_changed();
	}
}

void Display::update_focus_state() {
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
		notify_panels_dirty();
		if (focus_changed)
			focus_changed();
	}
}

void Display::notify_panels_output_changed() {
	for (auto &[hwnd, panel] : panels_) {
		(void)hwnd;
		if (panel && panel->on_dirty)
			panel->on_dirty();
	}
}

void Display::notify_panels_dirty() { notify_panels_output_changed(); }

} // namespace mangosu::win32

#endif
