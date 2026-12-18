#include "x11/display.h"
#include "x11/panel_surface.h"
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/Xrender.h>
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstring>

namespace mangosu::x11 {
namespace {

constexpr int kFallbackWidth = 1920;
constexpr int kFallbackHeight = 1080;

std::string lowercase(std::string value) {
	std::transform(value.begin(), value.end(), value.begin(),
				   [](unsigned char character) {
					   return static_cast<char>(std::tolower(character));
				   });
	return value;
}

} // namespace

Display::~Display() { destroy(); }

bool Display::connect(std::string &error) {
	display_ = XOpenDisplay(nullptr);
	if (!display_) {
		error = "unable to connect to the x11 display";
		return false;
	}

	screen_ = DefaultScreen(display_);
	root_ = RootWindow(display_, screen_);
	if (!init_visual(error)) {
		destroy();
		return false;
	}

	init_atoms();
	XSelectInput(display_, root_, PropertyChangeMask | SubstructureNotifyMask);

	int event_base = 0;
	int error_base = 0;
	has_randr_ = XRRQueryExtension(display_, &event_base, &error_base) == True;
	randr_event_base_ = event_base;
	randr_error_base_ = error_base;
	if (has_randr_)
		XRRSelectInput(display_, root_,
					   RRScreenChangeNotifyMask | RRCrtcChangeNotifyMask |
						   RROutputChangeNotifyMask);

	refresh_monitors();
	update_game_state();
	XFlush(display_);
	return true;
}

bool Display::init_visual(std::string &error) {
	visual_ = DefaultVisual(display_, screen_);
	depth_ = DefaultDepth(display_, screen_);
	colormap_ = DefaultColormap(display_, screen_);
	has_argb_ = false;

	XVisualInfo template_info{};
	template_info.screen = screen_;
	template_info.depth = 32;
	template_info.c_class = TrueColor;

	int count = 0;
	XVisualInfo *infos = XGetVisualInfo(
		display_, VisualScreenMask | VisualDepthMask | VisualClassMask,
		&template_info, &count);
	if (infos && count > 0) {
		for (int index = 0; index < count; index++) {
			XRenderPictFormat *format =
				XRenderFindVisualFormat(display_, infos[index].visual);
			if (format && format->type == PictTypeDirect &&
				format->direct.alphaMask) {
				visual_ = infos[index].visual;
				depth_ = infos[index].depth;
				colormap_ =
					XCreateColormap(display_, root_, visual_, AllocNone);
				has_argb_ = true;
				break;
			}
		}
	}
	if (infos)
		XFree(infos);

	if (!visual_) {
		error = "unable to find an x11 visual";
		return false;
	}
	return true;
}

void Display::init_atoms() {
	atom_net_active_window_ =
		XInternAtom(display_, "_NET_ACTIVE_WINDOW", False);
	atom_net_client_list_ = XInternAtom(display_, "_NET_CLIENT_LIST", False);
	atom_net_client_list_stacking_ =
		XInternAtom(display_, "_NET_CLIENT_LIST_STACKING", False);
	atom_net_wm_name_ = XInternAtom(display_, "_NET_WM_NAME", False);
	atom_utf8_string_ = XInternAtom(display_, "UTF8_STRING", False);
	atom_wm_name_ = XInternAtom(display_, "WM_NAME", False);
}

void Display::destroy() {
	if (display_) {
		if (colormap_ != None &&
			colormap_ != DefaultColormap(display_, screen_))
			XFreeColormap(display_, colormap_);
		XCloseDisplay(display_);
	}
	display_ = nullptr;
	root_ = None;
	visual_ = nullptr;
	colormap_ = None;
	monitors_.clear();
	clients_.clear();
	has_game_monitor_ = false;
}

int Display::fd() const { return display_ ? ConnectionNumber(display_) : -1; }

bool Display::flush() {
	if (!display_)
		return false;
	XFlush(display_);
	return true;
}

void Display::refresh_monitors() {
	monitors_.clear();
	if (!display_ || !has_randr_)
		return;

	int count = 0;
	XRRMonitorInfo *infos = XRRGetMonitors(display_, root_, True, &count);
	if (infos) {
		for (int index = 0; index < count; index++) {
			Monitor monitor;
			monitor.x = infos[index].x;
			monitor.y = infos[index].y;
			monitor.width = infos[index].width;
			monitor.height = infos[index].height;
			monitor.scale = 1;
			monitor.output =
				infos[index].noutput > 0 ? infos[index].outputs[0] : None;
			if (infos[index].name != None) {
				char *name = XGetAtomName(display_, infos[index].name);
				if (name) {
					monitor.name = name;
					XFree(name);
				}
			}
			monitors_.push_back(std::move(monitor));
		}
		XRRFreeMonitors(infos);
	}

	if (monitors_.empty()) {
		Monitor monitor;
		monitor.width = DisplayWidth(display_, screen_);
		monitor.height = DisplayHeight(display_, screen_);
		monitor.name = "default";
		monitors_.push_back(monitor);
	}
}

const Monitor *Display::monitor_for_window(int x, int y, int width,
										   int height) const {
	if (monitors_.empty())
		return nullptr;

	int center_x = x + std::max(width, 1) / 2;
	int center_y = y + std::max(height, 1) / 2;
	const Monitor *best = &monitors_.front();
	int best_area = -1;
	for (const Monitor &monitor : monitors_) {
		int left = std::max(center_x, monitor.x);
		int top = std::max(center_y, monitor.y);
		int right = std::min(center_x + 1, monitor.x + monitor.width);
		int bottom = std::min(center_y + 1, monitor.y + monitor.height);
		int area = std::max(0, right - left) * std::max(0, bottom - top);
		if (area > best_area) {
			best_area = area;
			best = &monitor;
		}
	}
	if (best_area > 0)
		return best;

	// fallback: closest monitor by center distance
	long best_distance = (1l << 60);
	for (const Monitor &monitor : monitors_) {
		long mx = static_cast<long>(monitor.x) + monitor.width / 2;
		long my = static_cast<long>(monitor.y) + monitor.height / 2;
		long dx = mx - center_x;
		long dy = my - center_y;
		long distance = dx * dx + dy * dy;
		if (distance < best_distance) {
			best_distance = distance;
			best = &monitor;
		}
	}
	return best;
}

const Monitor *Display::game_monitor() const {
	return has_game_monitor_ ? &game_monitor_ : nullptr;
}

int Display::default_scale() const {
	if (monitors_.empty())
		return 1;
	return std::max(monitors_.front().scale, 1);
}

int Display::default_screen_width() const {
	if (monitors_.empty())
		return kFallbackWidth;
	return monitors_.front().width > 0 ? monitors_.front().width
									   : kFallbackWidth;
}

int Display::default_screen_height() const {
	if (monitors_.empty())
		return kFallbackHeight;
	return monitors_.front().height > 0 ? monitors_.front().height
										: kFallbackHeight;
}

std::string Display::read_window_title(Window window) const {
	Atom type = None;
	int format = 0;
	unsigned long count = 0;
	unsigned long after = 0;
	unsigned char *data = nullptr;
	if (atom_net_wm_name_ != None &&
		XGetWindowProperty(display_, window, atom_net_wm_name_, 0, 1024, False,
						   atom_utf8_string_, &type, &format, &count, &after,
						   &data) == Success &&
		data && count > 0) {
		std::string title(reinterpret_cast<char *>(data), count);
		XFree(data);
		return title;
	}
	if (data)
		XFree(data);

	char *name = nullptr;
	if (XFetchName(display_, window, &name) > 0 && name) {
		std::string title(name);
		XFree(name);
		return title;
	}
	return {};
}

void Display::read_window_class(Window window, std::string &instance,
								std::string &app_id) const {
	XClassHint hint{};
	if (XGetClassHint(display_, window, &hint) == 0)
		return;
	if (hint.res_name)
		instance = hint.res_name;
	if (hint.res_class)
		app_id = hint.res_class;
	if (hint.res_name)
		XFree(hint.res_name);
	if (hint.res_class)
		XFree(hint.res_class);
}

Window Display::read_active_window() const {
	Atom type = None;
	int format = 0;
	unsigned long count = 0;
	unsigned long after = 0;
	unsigned char *data = nullptr;
	if (XGetWindowProperty(display_, root_, atom_net_active_window_, 0, 1,
						   False, XA_WINDOW, &type, &format, &count, &after,
						   &data) != Success ||
		!data) {
		if (data)
			XFree(data);
		return None;
	}
	Window window = None;
	if (type == XA_WINDOW && format == 32 && count > 0)
		window = *reinterpret_cast<Window *>(data);
	XFree(data);
	return window;
}

void Display::read_window_geometry(Window window, int &x, int &y, int &width,
								   int &height) const {
	Window root_return = None;
	int local_x = 0;
	int local_y = 0;
	unsigned int w = 0;
	unsigned int h = 0;
	unsigned int border = 0;
	unsigned int depth = 0;
	if (XGetGeometry(display_, window, &root_return, &local_x, &local_y, &w, &h,
					 &border, &depth) == 0)
		return;

	int root_x = 0;
	int root_y = 0;
	Window child = None;
	if (XTranslateCoordinates(display_, window, root_, 0, 0, &root_x, &root_y,
							  &child) != 0) {
		x = root_x;
		y = root_y;
	} else {
		x = local_x;
		y = local_y;
	}
	width = static_cast<int>(w);
	height = static_cast<int>(h);
}

Display::Client Display::read_client(Window window, Window active) const {
	Client client;
	client.window = window;
	client.active = (window != None && window == active);
	client.title = read_window_title(window);
	read_window_class(window, client.instance, client.app_id);
	read_window_geometry(window, client.x, client.y, client.width,
						 client.height);
	return client;
}

bool Display::refresh_clients() {
	clients_.clear();
	if (!display_)
		return false;

	Window active = read_active_window();
	Atom type = None;
	int format = 0;
	unsigned long count = 0;
	unsigned long after = 0;
	unsigned char *data = nullptr;
	Atom property = atom_net_client_list_stacking_ != None
						? atom_net_client_list_stacking_
						: atom_net_client_list_;
	if (property != None &&
		XGetWindowProperty(display_, root_, property, 0, 4096, False, XA_WINDOW,
						   &type, &format, &count, &after, &data) == Success &&
		data && type == XA_WINDOW && format == 32) {
		auto *windows = reinterpret_cast<Window *>(data);
		for (unsigned long index = 0; index < count; index++)
			clients_.push_back(read_client(windows[index], active));
		XFree(data);
		return true;
	}
	if (data)
		XFree(data);

	// fallback to a normal window tree walk
	Window root_return = None;
	Window parent_return = None;
	Window *children = nullptr;
	unsigned int child_count = 0;
	if (XQueryTree(display_, root_, &root_return, &parent_return, &children,
				   &child_count) != 0) {
		for (unsigned int index = 0; index < child_count; index++)
			clients_.push_back(read_client(children[index], active));
		if (children)
			XFree(children);
		return true;
	}
	return false;
}

bool Display::is_game_client(const Client &client) const {
	std::string app_id = lowercase(client.app_id);
	std::string instance = lowercase(client.instance);
	std::string title = lowercase(client.title);

	// ignore our own overlay windows
	if (app_id == "mangosu" || instance == "mangosu")
		return false;

	// mirror the wayland heuristics: osu window, gamescope window hosting
	// osu, wine window with osu in title, or plain title match
	if (app_id.rfind("osu", 0) == 0 || instance.rfind("osu", 0) == 0)
		return true;
	if (title.find("osu!") != std::string::npos ||
		title.find("osu!lazer") != std::string::npos)
		return true;
	if (app_id == "gamescope" || instance == "gamescope" ||
		app_id.find("wine") != std::string::npos ||
		instance.find("wine") != std::string::npos)
		return title.find("osu") != std::string::npos;
	return false;
}

bool Display::game_focused() const {
	// no toplevel data means we cannot tell, so keep the overlay visible
	if (!have_toplevel_info_)
		return true;

	bool found = false;
	for (const Client &client : clients_) {
		if (!is_game_client(client))
			continue;
		found = true;
		if (client.active)
			return true;
	}
	// strict when we can enumerate windows: hide if osu is not active/found
	if (found)
		return false;
	return !clients_.empty() ? false : true;
}

void Display::set_tracked_window(Window window) {
	if (tracked_window_ == window)
		return;
	if (display_ && tracked_window_ != None)
		XSelectInput(display_, tracked_window_, NoEventMask);
	tracked_window_ = window;
	if (display_ && tracked_window_ != None)
		XSelectInput(display_, tracked_window_,
					 StructureNotifyMask | PropertyChangeMask);
}

bool Display::window_minimized(Window window) const {
	if (!display_ || window == None)
		return false;
	Atom type = None;
	int format = 0;
	unsigned long count = 0;
	unsigned long after = 0;
	unsigned char *data = nullptr;
	Atom net_wm_state = XInternAtom(display_, "_NET_WM_STATE", False);
	Atom hidden = XInternAtom(display_, "_NET_WM_STATE_HIDDEN", False);
	if (XGetWindowProperty(display_, window, net_wm_state, 0, 64, False,
						   XA_ATOM, &type, &format, &count, &after,
						   &data) == Success &&
		data && type == XA_ATOM && format == 32) {
		auto *atoms = reinterpret_cast<Atom *>(data);
		for (unsigned long i = 0; i < count; ++i) {
			if (atoms[i] == hidden) {
				XFree(data);
				return true;
			}
		}
		XFree(data);
		return false;
	}
	if (data)
		XFree(data);

	// fallback: WM_STATE IconicState
	Atom wm_state = XInternAtom(display_, "WM_STATE", False);
	if (XGetWindowProperty(display_, window, wm_state, 0, 2, False, wm_state,
						   &type, &format, &count, &after, &data) == Success &&
		data && count >= 1) {
		long state = *reinterpret_cast<long *>(data);
		XFree(data);
		return state == IconicState;
	}
	if (data)
		XFree(data);
	return false;
}

void Display::update_game_state() {
	have_toplevel_info_ = refresh_clients();

	const Monitor *target = nullptr;
	const Client *chosen = nullptr;
	bool found = false;
	bool focused = false;
	for (const Client &client : clients_) {
		if (!is_game_client(client))
			continue;
		found = true;
		const Monitor *monitor =
			monitor_for_window(client.x, client.y, client.width, client.height);
		if (client.active) {
			target = monitor;
			chosen = &client;
			focused = true;
			break;
		}
		if (!target) {
			target = monitor;
			chosen = &client;
		}
	}
	if (!found)
		focused = false;

	GameWindow next_window{};
	if (chosen) {
		next_window.present = true;
		next_window.active = chosen->active;
		next_window.x = chosen->x;
		next_window.y = chosen->y;
		next_window.width = chosen->width;
		next_window.height = chosen->height;
		set_tracked_window(chosen->window);
		if (window_minimized(chosen->window)) {
			next_window.active = false;
			focused = false;
		}
	} else {
		set_tracked_window(None);
	}

	bool monitor_changed = false;
	if (target) {
		Monitor next = *target;
		monitor_changed = !has_game_monitor_ || next.x != game_monitor_.x ||
						  next.y != game_monitor_.y ||
						  next.width != game_monitor_.width ||
						  next.height != game_monitor_.height ||
						  next.scale != game_monitor_.scale;
		game_monitor_ = next;
		has_game_monitor_ = true;
	} else {
		monitor_changed = has_game_monitor_;
		has_game_monitor_ = false;
	}

	bool window_changed = next_window.present != game_window_.present ||
						  next_window.active != game_window_.active ||
						  next_window.x != game_window_.x ||
						  next_window.y != game_window_.y ||
						  next_window.width != game_window_.width ||
						  next_window.height != game_window_.height;
	game_window_ = next_window;

	if (monitor_changed && game_output_changed)
		game_output_changed();
	if (window_changed && output_changed)
		output_changed();

	if (focused != last_game_focused_) {
		last_game_focused_ = focused;
		if (focus_changed)
			focus_changed();
	}
}

void Display::handle_property_notify(const XPropertyEvent &event) {
	if (event.window != root_)
		return;

	if (event.atom == atom_net_active_window_ ||
		event.atom == atom_net_client_list_ ||
		event.atom == atom_net_client_list_stacking_) {
		update_game_state();
	}
}

void Display::register_window(Window window, std::function<void()> on_expose) {
	panel_callbacks_[window] = std::move(on_expose);
}

void Display::unregister_window(Window window) {
	panel_callbacks_.erase(window);
}

bool Display::dispatch() {
	if (!display_)
		return false;
	dispatch_pending();
	return true;
}

void Display::dispatch_pending() {
	if (!display_)
		return;

	bool geometry_changed = false;
	while (XPending(display_) > 0) {
		XEvent event;
		XNextEvent(display_, &event);

		switch (event.type) {
		case PropertyNotify:
			handle_property_notify(event.xproperty);
			break;
		case ConfigureNotify:
			if (event.xconfigure.window == root_)
				geometry_changed = true;
			else if (event.xconfigure.window == tracked_window_)
				update_game_state();
			break;
		case UnmapNotify:
		case MapNotify:
			if (event.xany.window == tracked_window_ ||
				event.xany.window == root_)
				update_game_state();
			break;
		case Expose:
			if (event.xexpose.count == 0) {
				auto it = panel_callbacks_.find(event.xexpose.window);
				if (it != panel_callbacks_.end() && it->second)
					it->second();
			}
			break;
		default:
			break;
		}

		if (has_randr_) {
			if (event.type == randr_event_base_ + RRScreenChangeNotify) {
				XRRUpdateConfiguration(&event);
				geometry_changed = true;
			} else if (event.type == randr_event_base_ + RRNotify) {
				geometry_changed = true;
			}
		}
	}

	if (geometry_changed) {
		refresh_monitors();
		update_game_state();
		if (output_changed)
			output_changed();
	}
}

void Display::tick() {
	auto now = std::chrono::steady_clock::now();
	if (now < next_poll_)
		return;
	next_poll_ = now + std::chrono::milliseconds(500);
	update_game_state();
}

std::unique_ptr<platform::PanelSurface>
Display::create_panel_surface(const std::string &name_space) {
	return std::make_unique<PanelSurface>(*this, name_space);
}

} // namespace mangosu::x11
