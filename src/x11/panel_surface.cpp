#include "x11/panel_surface.h"
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/shape.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <unistd.h>
#include <vector>

namespace mangosu::x11 {
namespace {

void set_class_hint(::Display *display, Window window, const char *name) {
	XClassHint hint;
	hint.res_name = const_cast<char *>(name);
	hint.res_class = const_cast<char *>("mangosu");
	XSetClassHint(display, window, &hint);
}

void set_atom_list(::Display *display, Window window, const char *property_name,
				   const std::vector<Atom> &atoms) {
	Atom property = XInternAtom(display, property_name, False);
	XChangeProperty(display, window, property, XA_ATOM, 32, PropModeReplace,
					reinterpret_cast<const unsigned char *>(atoms.data()),
					static_cast<int>(atoms.size()));
}

} // namespace

PanelSurface::PanelSurface(Display &display, std::string name_space)
	: display_(display), name_space_(std::move(name_space)) {
	monitor_ = display_.game_monitor();

	XSetWindowAttributes attributes{};
	attributes.colormap = display_.colormap();
	attributes.override_redirect = True;
	attributes.border_pixel = 0;
	attributes.background_pixel = 0;
	attributes.event_mask = ExposureMask | StructureNotifyMask |
							PropertyChangeMask | VisibilityChangeMask;

	unsigned long mask = CWColormap | CWBorderPixel | CWBackPixel |
						 CWEventMask | CWOverrideRedirect;
	window_ = XCreateWindow(display_.xdisplay(), display_.root(), 0, 0, 1, 1, 0,
							display_.depth(), InputOutput, display_.visual(),
							mask, &attributes);
	if (window_ == None) {
		std::fprintf(stderr, "mangosu: unable to create x11 window\n");
		closed_ = true;
		return;
	}
	gc_ = XCreateGC(display_.xdisplay(), window_, 0, nullptr);

	setup_window_properties();
	apply_click_through();
	display_.register_window(window_, [this] {
		if (on_dirty)
			on_dirty();
	});
	XMapRaised(display_.xdisplay(), window_);
	XFlush(display_.xdisplay());
}

PanelSurface::~PanelSurface() {
	if (window_ != None)
		display_.unregister_window(window_);
	if (gc_ != None)
		XFreeGC(display_.xdisplay(), gc_);
	if (window_ != None)
		XDestroyWindow(display_.xdisplay(), window_);
}

void PanelSurface::setup_window_properties() {
	set_class_hint(display_.xdisplay(), window_, name_space_.c_str());
	XStoreName(display_.xdisplay(), window_, name_space_.c_str());
	XSizeHints size_hints{};
	size_hints.flags = PMinSize | PMaxSize;
	size_hints.min_width = 1;
	size_hints.min_height = 1;
	size_hints.max_width = 1;
	size_hints.max_height = 1;
	XSetWMNormalHints(display_.xdisplay(), window_, &size_hints);

	Atom utf8 = XInternAtom(display_.xdisplay(), "UTF8_STRING", False);
	Atom net_wm_name = XInternAtom(display_.xdisplay(), "_NET_WM_NAME", False);
	XChangeProperty(
		display_.xdisplay(), window_, net_wm_name, utf8, 8, PropModeReplace,
		reinterpret_cast<const unsigned char *>(name_space_.c_str()),
		static_cast<int>(name_space_.size()));

	Atom net_wm_window_type =
		XInternAtom(display_.xdisplay(), "_NET_WM_WINDOW_TYPE", False);
	Atom type_dock =
		XInternAtom(display_.xdisplay(), "_NET_WM_WINDOW_TYPE_DOCK", False);
	Atom type_notification = XInternAtom(
		display_.xdisplay(), "_NET_WM_WINDOW_TYPE_NOTIFICATION", False);
	std::vector<Atom> types = {type_dock, type_notification};
	XChangeProperty(display_.xdisplay(), window_, net_wm_window_type, XA_ATOM,
					32, PropModeReplace,
					reinterpret_cast<const unsigned char *>(types.data()),
					static_cast<int>(types.size()));

	std::vector<Atom> states;
	states.push_back(
		XInternAtom(display_.xdisplay(), "_NET_WM_STATE_ABOVE", False));
	states.push_back(
		XInternAtom(display_.xdisplay(), "_NET_WM_STATE_STICKY", False));
	states.push_back(
		XInternAtom(display_.xdisplay(), "_NET_WM_STATE_SKIP_TASKBAR", False));
	states.push_back(
		XInternAtom(display_.xdisplay(), "_NET_WM_STATE_SKIP_PAGER", False));
	set_atom_list(display_.xdisplay(), window_, "_NET_WM_STATE", states);

	long desktop = -1; // all desktops
	Atom net_wm_desktop =
		XInternAtom(display_.xdisplay(), "_NET_WM_DESKTOP", False);
	XChangeProperty(display_.xdisplay(), window_, net_wm_desktop, XA_CARDINAL,
					32, PropModeReplace,
					reinterpret_cast<const unsigned char *>(&desktop), 1);

	Atom pid_atom = XInternAtom(display_.xdisplay(), "_NET_WM_PID", False);
	long pid = static_cast<long>(::getpid());
	XChangeProperty(display_.xdisplay(), window_, pid_atom, XA_CARDINAL, 32,
					PropModeReplace,
					reinterpret_cast<const unsigned char *>(&pid), 1);

	XWMHints hints{};
	hints.flags = InputHint;
	hints.input = False;
	XSetWMHints(display_.xdisplay(), window_, &hints);

	// some WMs honor _NET_WM_WINDOW_TYPE + state only after map; keep this
	// window out of focus ring where possible
	Atom protocols = XInternAtom(display_.xdisplay(), "WM_PROTOCOLS", False);
	Atom take_focus = XInternAtom(display_.xdisplay(), "WM_TAKE_FOCUS", False);
	// don't set WM_TAKE_FOCUS
	(void)protocols;
	(void)take_focus;

	// ask the window manager to keep this window above others
	XClientMessageEvent event{};
	event.type = ClientMessage;
	event.window = window_;
	event.message_type =
		XInternAtom(display_.xdisplay(), "_NET_WM_STATE", False);
	event.format = 32;
	event.data.l[0] = 1; // _NET_WM_STATE_ADD
	event.data.l[1] = static_cast<long>(
		XInternAtom(display_.xdisplay(), "_NET_WM_STATE_ABOVE", False));
	event.data.l[2] = 0;
	event.data.l[3] = 1;
	event.data.l[4] = 0;
	XSendEvent(display_.xdisplay(), display_.root(), False,
			   SubstructureRedirectMask | SubstructureNotifyMask,
			   reinterpret_cast<XEvent *>(&event));
}

void PanelSurface::apply_click_through() {
	// empty input region makes the overlay click-through
	XserverRegion region = XFixesCreateRegion(display_.xdisplay(), nullptr, 0);
	XFixesSetWindowShapeRegion(display_.xdisplay(), window_, ShapeInput, 0, 0,
							   region);
	XFixesDestroyRegion(display_.xdisplay(), region);

	// also set legacy Shape extension for WMs lacking XFixes shape handling
	XRectangle rect{};
	rect.x = 0;
	rect.y = 0;
	rect.width = 0;
	rect.height = 0;
	XShapeCombineRectangles(display_.xdisplay(), window_, ShapeInput, 0, 0,
							&rect, 0, ShapeSet, YXBanded);
}

void PanelSurface::update_monitor() { monitor_ = display_.game_monitor(); }

int PanelSurface::scale() const {
	if (monitor_)
		return std::max(monitor_->scale, 1);
	return display_.default_scale();
}

int PanelSurface::screen_width() const {
	const auto game = display_.game_window();
	if (game.present && game.width > 0)
		return game.width;
	if (monitor_)
		return monitor_->width > 0 ? monitor_->width : 1920;
	return display_.default_screen_width();
}

int PanelSurface::screen_height() const {
	const auto game = display_.game_window();
	if (game.present && game.height > 0)
		return game.height;
	if (monitor_)
		return monitor_->height > 0 ? monitor_->height : 1080;
	return display_.default_screen_height();
}

bool PanelSurface::sync(uint32_t width, uint32_t height, int left, int top,
						uint32_t &configured_width,
						uint32_t &configured_height) {
	if (window_ == None || closed_)
		return false;

	update_monitor();
	int origin_x = monitor_ ? monitor_->x : 0;
	int origin_y = monitor_ ? monitor_->y : 0;
	int area_width = screen_width();
	int area_height = screen_height();

	const auto game = display_.game_window();
	if (game.present && game.width > 0 && game.height > 0) {
		origin_x = game.x;
		origin_y = game.y;
		area_width = game.width;
		area_height = game.height;
	}

	int absolute_left = origin_x + left;
	int absolute_top = origin_y + top;

	// keep panel inside the target area when possible
	int max_left = origin_x + std::max(area_width - static_cast<int>(width), 0);
	int max_top =
		origin_y + std::max(area_height - static_cast<int>(height), 0);
	absolute_left = std::clamp(absolute_left, origin_x, max_left);
	absolute_top = std::clamp(absolute_top, origin_y, max_top);

	// strict in-window behavior: show only when the osu window is
	// present/focused
	bool visible_window = false;
	if (game.present)
		visible_window = display_.game_focused();
	else
		visible_window = false;

	if (static_cast<uint32_t>(absolute_left) !=
			static_cast<uint32_t>(current_left_) ||
		static_cast<uint32_t>(absolute_top) !=
			static_cast<uint32_t>(current_top_) ||
		width != current_width_ || height != current_height_) {
		XMoveResizeWindow(display_.xdisplay(), window_, absolute_left,
						  absolute_top, width, height);
		XSizeHints size_hints{};
		size_hints.flags = PMinSize | PMaxSize | PPosition | PSize;
		size_hints.x = absolute_left;
		size_hints.y = absolute_top;
		size_hints.width = static_cast<int>(width);
		size_hints.height = static_cast<int>(height);
		size_hints.min_width = static_cast<int>(width);
		size_hints.min_height = static_cast<int>(height);
		size_hints.max_width = static_cast<int>(width);
		size_hints.max_height = static_cast<int>(height);
		XSetWMNormalHints(display_.xdisplay(), window_, &size_hints);
		current_left_ = absolute_left;
		current_top_ = absolute_top;
		current_width_ = width;
		current_height_ = height;
	}
	if (visible_window) {
		if (!mapped_) {
			XMapWindow(display_.xdisplay(), window_);
			mapped_ = true;
		}
		XRaiseWindow(display_.xdisplay(), window_);
	} else {
		if (mapped_) {
			XUnmapWindow(display_.xdisplay(), window_);
			mapped_ = false;
		}
	}

	configured_width = width;
	configured_height = height;
	return true;
}

cairo_t *PanelSurface::begin_frame(int pixel_width, int pixel_height,
								   int /*scale*/) {
	if (!buffer_ || buffer_->width() != pixel_width ||
		buffer_->height() != pixel_height) {
		buffer_ =
			std::make_unique<platform::CairoBuffer>(pixel_width, pixel_height);
	}
	if (!buffer_ || !buffer_->valid())
		return nullptr;
	return buffer_->cairo();
}

void PanelSurface::present_frame(uint32_t width, uint32_t height) {
	(void)width;
	(void)height;
	if (window_ == None || !buffer_ || !buffer_->valid())
		return;

	cairo_surface_flush(buffer_->surface());
	// XCreateImage depth/format must match the window; use 32bpp for 32-bit
	// visuals and 24/32 as appropriate for the default visual.
	XImage *image = XCreateImage(
		display_.xdisplay(), display_.visual(),
		static_cast<unsigned int>(display_.depth()), ZPixmap, 0,
		reinterpret_cast<char *>(buffer_->data()),
		static_cast<unsigned int>(buffer_->width()),
		static_cast<unsigned int>(buffer_->height()), 32, buffer_->stride());
	if (image)
		XInitImage(image);
	if (image) {
		GC gc = gc_ ? gc_ : DefaultGC(display_.xdisplay(), display_.screen());
		XPutImage(display_.xdisplay(), window_, gc, image, 0, 0, 0, 0,
				  static_cast<unsigned int>(buffer_->width()),
				  static_cast<unsigned int>(buffer_->height()));
		image->data = nullptr;
		XDestroyImage(image);
	}

	XFlush(display_.xdisplay());
}

} // namespace mangosu::x11
