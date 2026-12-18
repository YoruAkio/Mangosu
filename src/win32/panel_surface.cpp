#ifdef _WIN32

#include "win32/panel_surface.h"
#include "win32/display.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <cwchar>

namespace mangosu::win32 {
namespace {

constexpr wchar_t kPanelClass[] = L"mangosu-panel";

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

bool register_panel_class(HINSTANCE instance) {
	WNDCLASSEXW wc{};
	wc.cbSize = sizeof(wc);
	wc.style = CS_HREDRAW | CS_VREDRAW;
	wc.lpfnWndProc = DefWindowProcW;
	wc.hInstance = instance;
	wc.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
	wc.lpszClassName = kPanelClass;
	if (RegisterClassExW(&wc))
		return true;
	return GetLastError() == ERROR_CLASS_ALREADY_EXISTS;
}

} // namespace

PanelSurface::PanelSurface(Display &display, std::string name_space)
	: display_(display), name_space_(std::move(name_space)) {
	ensure_window();
}

PanelSurface::~PanelSurface() {
	destroy_buffer();
	if (hwnd_) {
		display_.unregister_panel(hwnd_);
		DestroyWindow(hwnd_);
		hwnd_ = nullptr;
	}
}

bool PanelSurface::ensure_window() {
	if (hwnd_)
		return true;

	HINSTANCE instance = GetModuleHandleW(nullptr);
	if (!register_panel_class(instance)) {
		std::fprintf(stderr, "mangosu: unable to register win32 panel class\n");
		closed_ = true;
		return false;
	}

	const std::wstring title = wide_from_utf8(name_space_);
	const DWORD ex_style = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST |
						   WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
	const DWORD style = WS_POPUP;
	hwnd_ = CreateWindowExW(ex_style, kPanelClass,
							title.empty() ? L"mangosu" : title.c_str(), style,
							0, 0, 1, 1, nullptr, nullptr, instance, nullptr);
	if (!hwnd_) {
		std::fprintf(stderr, "mangosu: unable to create win32 panel window\n");
		closed_ = true;
		return false;
	}

	display_.register_panel(hwnd_, this);
	ShowWindow(hwnd_, SW_HIDE);
	return true;
}

void PanelSurface::destroy_buffer() {
	if (cairo_) {
		cairo_destroy(cairo_);
		cairo_ = nullptr;
	}
	if (surface_) {
		cairo_surface_destroy(surface_);
		surface_ = nullptr;
	}
	if (mem_dc_) {
		if (old_bitmap_)
			SelectObject(mem_dc_, old_bitmap_);
		DeleteDC(mem_dc_);
		mem_dc_ = nullptr;
		old_bitmap_ = nullptr;
	}
	if (dib_) {
		DeleteObject(dib_);
		dib_ = nullptr;
	}
	bits_ = nullptr;
	buffer_width_ = 0;
	buffer_height_ = 0;
}

bool PanelSurface::ensure_buffer(int width, int height) {
	width = std::max(width, 1);
	height = std::max(height, 1);
	if (cairo_ && width == buffer_width_ && height == buffer_height_)
		return true;

	destroy_buffer();

	BITMAPINFO info{};
	info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	info.bmiHeader.biWidth = width;
	info.bmiHeader.biHeight = -height; // top-down
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	info.bmiHeader.biCompression = BI_RGB;

	HDC screen = GetDC(nullptr);
	mem_dc_ = CreateCompatibleDC(screen);
	dib_ = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits_, nullptr, 0);
	ReleaseDC(nullptr, screen);
	if (!mem_dc_ || !dib_ || !bits_) {
		destroy_buffer();
		return false;
	}
	old_bitmap_ = static_cast<HBITMAP>(SelectObject(mem_dc_, dib_));

	surface_ = cairo_image_surface_create_for_data(
		static_cast<unsigned char *>(bits_), CAIRO_FORMAT_ARGB32, width, height,
		width * 4);
	if (cairo_surface_status(surface_) != CAIRO_STATUS_SUCCESS) {
		destroy_buffer();
		return false;
	}
	cairo_ = cairo_create(surface_);
	if (cairo_status(cairo_) != CAIRO_STATUS_SUCCESS) {
		destroy_buffer();
		return false;
	}

	buffer_width_ = width;
	buffer_height_ = height;
	return true;
}

int PanelSurface::scale() const { return display_.game_monitor().scale; }

int PanelSurface::screen_width() const { return display_.game_client_width(); }

int PanelSurface::screen_height() const {
	return display_.game_client_height();
}

void PanelSurface::update_visibility() {
	if (!hwnd_)
		return;
	const bool iconic =
		display_.game_window() && IsIconic(display_.game_window()) != FALSE;
	const bool should_show = visible_ && display_.has_game_window() && !iconic;
	ShowWindow(hwnd_, should_show ? SW_SHOWNOACTIVATE : SW_HIDE);
}

bool PanelSurface::sync(uint32_t width, uint32_t height, int left, int top,
						uint32_t &configured_width,
						uint32_t &configured_height) {
	if (!ensure_window() || closed_)
		return false;

	logical_width_ = std::max<uint32_t>(1, width);
	logical_height_ = std::max<uint32_t>(1, height);
	left_ = left;
	top_ = top;

	// position immediately so tracking feels responsive even before next paint
	if (display_.has_game_window()) {
		POINT origin = display_.game_client_origin();
		const bool iconic = display_.game_window() &&
							IsIconic(display_.game_window()) != FALSE;
		const bool show = visible_ && !iconic;
		SetWindowPos(hwnd_, HWND_TOPMOST, origin.x + left_, origin.y + top_, 0,
					 0,
					 SWP_NOACTIVATE | SWP_NOSIZE |
						 (show ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
	} else {
		ShowWindow(hwnd_, SW_HIDE);
	}

	configured_width = logical_width_;
	configured_height = logical_height_;
	return true;
}

cairo_t *PanelSurface::begin_frame(int pixel_width, int pixel_height,
								   int /*scale*/) {
	if (!ensure_buffer(pixel_width, pixel_height))
		return nullptr;
	return cairo_;
}

void PanelSurface::present_frame(uint32_t width, uint32_t height) {
	visible_ = width > 1 && height > 1;
	if (!hwnd_ || !mem_dc_)
		return;

	update_visibility();
	const bool iconic =
		display_.game_window() && IsIconic(display_.game_window()) != FALSE;
	if (!visible_ || !display_.has_game_window() || iconic)
		return;

	if (surface_)
		cairo_surface_flush(surface_);

	POINT origin = display_.game_client_origin();
	POINT position{origin.x + left_, origin.y + top_};
	SIZE size{static_cast<LONG>(buffer_width_),
			  static_cast<LONG>(buffer_height_)};
	POINT source{0, 0};

	BLENDFUNCTION blend{};
	blend.BlendOp = AC_SRC_OVER;
	blend.SourceConstantAlpha = 255;
	blend.AlphaFormat = AC_SRC_ALPHA;

	// keep topmost without activating
	SetWindowPos(hwnd_, HWND_TOPMOST, position.x, position.y, size.cx, size.cy,
				 SWP_NOACTIVATE | SWP_SHOWWINDOW);

	HDC screen = GetDC(nullptr);
	UpdateLayeredWindow(hwnd_, screen, &position, &size, mem_dc_, &source, 0,
						&blend, ULW_ALPHA);
	ReleaseDC(nullptr, screen);
}

} // namespace mangosu::win32

#endif
