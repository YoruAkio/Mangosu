#include "overlay/mods_panel.h"
#include "render/mod_icons.h"
#include "render/painter.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace mangosu {
namespace {

constexpr double width_animation = 0.20;
constexpr double icon_animation = 0.22;
constexpr double icon_stagger = 0.035;
constexpr double icon_start_scale = 0.62;

double now_seconds() {
	using namespace std::chrono;
	return duration<double>(steady_clock::now().time_since_epoch()).count();
}

double ease_out_cubic(double progress) {
	progress = std::clamp(progress, 0.0, 1.0);
	return 1.0 - std::pow(1.0 - progress, 3.0);
}

} // namespace

ModsPanel::ModsPanel(platform::Display &display, const Theme &theme,
					 const Panel &anchor, int margin)
	: Panel(display, "mangosu-mods", margin, 0.0, 0.0), theme_(theme),
	  anchor_(anchor) {}

double ModsPanel::pill_height() const {
	return theme_.mod_icon_size + theme_.mod_padding * 2.0;
}

double ModsPanel::pill_width(size_t count) const {
	if (count == 0)
		return 0.0;
	return theme_.mod_padding * 2.0 +
		   static_cast<double>(count) * theme_.mod_icon_size +
		   static_cast<double>(count - 1) * theme_.mod_gap;
}

double ModsPanel::icon_distance(size_t count, size_t index) const {
	return theme_.mod_padding +
		   static_cast<double>(count - 1 - index) *
			   (theme_.mod_icon_size + theme_.mod_gap) +
		   theme_.mod_icon_size / 2.0;
}

double ModsPanel::transition(double now) const {
	return ease_out_cubic((now - width_start_) / width_animation);
}

double ModsPanel::animated_width(double now) const {
	if (width_to_ <= width_from_)
		return width_to_;

	return width_from_ + (width_to_ - width_from_) * transition(now);
}

void ModsPanel::set_state(const GameState &state) {
	double now = now_seconds();
	std::vector<std::string> next =
		state.has_beatmap ? state.mods : std::vector<std::string>{};

	if (next != mods_) {
		double current = animated_width(now);
		double layout = transition(now);
		std::vector<Icon> previous = std::move(icons_);
		mods_ = next;
		icons_.clear();

		size_t count = mods_.size();
		for (size_t index = 0; index < count; index++) {
			Icon icon;
			icon.acronym = mods_[index];
			icon.to_distance = icon_distance(count, index);

			auto found = std::find_if(
				previous.begin(), previous.end(),
				[&](const Icon &old) { return old.acronym == icon.acronym; });
			icon.animate = found == previous.end();
			if (icon.animate) {
				icon.from_distance = icon.to_distance;
			} else {
				// keep in-flight icons moving from their current position
				icon.from_distance =
					found->from_distance +
					(found->to_distance - found->from_distance) * layout;
			}

			// reveal from the right edge so the bar grows leftwards
			icon.start =
				now + static_cast<double>(count - 1 - index) * icon_stagger;
			icons_.push_back(std::move(icon));
		}

		double target = pill_width(count);
		// shrinking the surface is immediate, growth rolls to the left
		width_from_ = std::min(current, target);
		width_to_ = target;
		width_start_ = now;
		mark_dirty();
	}
}

bool ModsPanel::animating() const {
	double now = now_seconds();
	// the layout transition also moves surviving icons when the count changes
	if (now < width_start_ + width_animation)
		return true;
	for (const Icon &icon : icons_) {
		if (icon.animate && now < icon.start + icon_animation)
			return true;
	}
	return false;
}

Panel::Size ModsPanel::measure(render::Painter &) {
	if (icons_.empty() || !anchor_.placement().visible)
		return {};
	return Size{.width = pill_width(icons_.size()), .height = pill_height()};
}

void ModsPanel::position(uint32_t width, uint32_t height, int &left,
						 int &top) const {
	const PanelPlacement &anchor = anchor_.placement();
	if (!anchor.visible) {
		left = margin();
		top = margin();
		return;
	}

	int right = anchor.left + static_cast<int>(anchor.width) -
				std::lround(theme_.mod_right_inset);
	int wanted_top =
		anchor.top - static_cast<int>(height) + std::lround(theme_.mod_overlap);
	int max_left =
		std::max(screen_width() - static_cast<int>(width) - margin(), margin());
	int max_top = std::max(
		screen_height() - static_cast<int>(height) - margin(), margin());
	left = std::clamp(right - static_cast<int>(width), margin(), max_left);
	top = std::clamp(wanted_top, margin(), max_top);
}

void ModsPanel::paint(render::Painter &painter, uint32_t, uint32_t) {
	if (icons_.empty())
		return;

	double now = now_seconds();
	double height = pill_height();
	double target = pill_width(icons_.size());
	double width = std::min(animated_width(now), target);
	if (width <= 0.0)
		return;

	// the right edge stays on the stats panel while the bar grows leftwards
	double left = target - width;
	painter.fill_rounded_rect(left, 0.0, width, height, height / 2.0,
							  theme_.mod_panel);
	painter.clip_rect(left, 0.0, width, height);

	double center_y = height / 2.0;
	double layout = transition(now);
	for (const Icon &icon : icons_) {
		double distance = icon.from_distance +
						  (icon.to_distance - icon.from_distance) * layout;
		double center_x = target - distance;
		double progress = 1.0;
		if (icon.animate)
			progress = (now - icon.start) / icon_animation;
		double eased = ease_out_cubic(progress);
		double scale = icon.animate
						   ? icon_start_scale + (1.0 - icon_start_scale) * eased
						   : 1.0;
		Color color = theme_.mod_icon;
		if (icon.animate)
			color.a *= std::clamp(progress, 0.0, 1.0);

		cairo_surface_t *surface = render::mod_icon(icon.acronym);
		double box = theme_.mod_icon_size * scale;
		if (surface) {
			double image_width = cairo_image_surface_get_width(surface);
			double image_height = cairo_image_surface_get_height(surface);
			double draw_width = box;
			double draw_height = box;
			if (image_width > image_height)
				draw_height = box * image_height / image_width;
			else if (image_height > image_width)
				draw_width = box * image_width / image_height;
			painter.draw_image(surface, center_x - draw_width / 2.0,
							   center_y - draw_height / 2.0, draw_width,
							   draw_height, color);
		} else {
			TextStyle style = theme_.mod_label;
			style.size *= scale;
			style.color = color;
			double text_height = painter.text_height(icon.acronym, style);
			painter.draw_text_centered(icon.acronym, style, center_x,
									   center_y - text_height / 2.0);
		}
	}

	painter.restore_state();
}

} // namespace mangosu
