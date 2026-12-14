#include "overlay/stats_panel.h"
#include "render/painter.h"
#include "util/format.h"
#include <algorithm>

namespace mangosu {

StatsPanel::StatsPanel(wayland::Display &display, const Theme &theme,
					   int margin, double position)
	: Panel(display, "mangosu-stats",
			ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
				ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT,
			margin, position),
	  theme_(theme) {}

void StatsPanel::set_state(const GameState &state) {
	state_ = state;
	mark_dirty();
}

void StatsPanel::build(render::Painter &painter) {
	layout_ = {};
	if (!state_.has_beatmap)
		return;

	double scale = theme_.ui_scale;
	double padding_x = theme_.padding_x;
	double padding_y = theme_.padding_y;

	double pp = state_.pp > 0.005 ? state_.pp : state_.pp_fc;
	layout_.pp_text = format_integer(pp) + "pp";

	layout_.numbers = {
		std::to_string(state_.hits.great),
		std::to_string(state_.hits.ok),
		std::to_string(state_.hits.meh),
		std::to_string(state_.hits.miss),
	};

	double number_width = painter.text_width("0000", theme_.hit_count);
	for (const std::string &number : layout_.numbers)
		number_width = std::max(number_width,
								painter.text_width(number, theme_.hit_count));
	layout_.column_width = std::max(number_width + 16.0 * scale, 64.0 * scale);

	double pp_width = std::max(painter.text_width(layout_.pp_text, theme_.pp),
							   painter.text_width("000pp", theme_.pp));
	double number_height = painter.line_height(theme_.hit_count);
	double bar_height = 4.0 * scale;
	double bar_gap = 12.0 * scale;
	double gap = 20.0 * scale;
	double divider_width = 2.0 * scale;

	layout_.row_top = padding_y;
	layout_.divider_x = padding_x + layout_.column_width * 4.0 + gap;
	layout_.divider_top = layout_.row_top - 4.0 * scale;
	layout_.divider_height = number_height + 8.0 * scale;
	layout_.pp_x = layout_.divider_x + divider_width + gap;
	layout_.width = layout_.pp_x + pp_width + padding_x;
	layout_.height = padding_y * 2.0 + number_height + bar_gap + bar_height;
	layout_.bar_x = padding_x;
	layout_.bar_y = padding_y + number_height + bar_gap;
	layout_.bar_width = layout_.width - padding_x * 2.0;
	layout_.bar_height = bar_height;
	layout_.visible = true;
}

Panel::Size StatsPanel::measure(render::Painter &painter) {
	build(painter);
	if (!layout_.visible)
		return {};
	return Size{.width = layout_.width, .height = layout_.height};
}

void StatsPanel::paint(render::Painter &painter, uint32_t width,
					   uint32_t height) {
	double panel_width = width;
	double panel_height = height;
	painter.fill_rounded_rect(0.0, 0.0, panel_width, panel_height,
							  theme_.radius, theme_.panel);

	const Color colors[] = {theme_.great, theme_.ok, theme_.meh, theme_.miss};
	for (size_t i = 0; i < layout_.numbers.size(); i++) {
		TextStyle style = theme_.hit_count;
		style.color = colors[i];
		double center_x = theme_.padding_x +
						  layout_.column_width * (static_cast<double>(i) + 0.5);
		painter.draw_text_centered(layout_.numbers[i], style, center_x,
								   layout_.row_top);
	}

	painter.draw_line(layout_.divider_x, layout_.divider_top, layout_.divider_x,
					  layout_.divider_top + layout_.divider_height,
					  Color{1.0, 1.0, 1.0, 0.85}, 2.0 * theme_.ui_scale);

	painter.draw_text(layout_.pp_text, theme_.pp, layout_.pp_x,
					  layout_.row_top);

	double bar_radius = layout_.bar_height / 2.0;
	painter.fill_rounded_rect(layout_.bar_x, layout_.bar_y, layout_.bar_width,
							  layout_.bar_height, bar_radius,
							  theme_.progress_track);

	double progress = std::clamp(state_.progress, 0.0, 1.0);
	double fill_width = layout_.bar_width * progress;
	if (fill_width > 0.0) {
		painter.fill_rounded_rect(layout_.bar_x, layout_.bar_y, fill_width,
								  layout_.bar_height, bar_radius,
								  theme_.progress_fill);
	}
}

} // namespace mangosu
