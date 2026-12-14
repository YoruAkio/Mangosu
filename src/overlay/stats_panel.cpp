#include "overlay/stats_panel.h"
#include "render/painter.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace mangosu {
namespace {

// great can pass 999 on long maps, the other counters rarely do
constexpr std::array<int, 4> reserved_count_digits = {4, 3, 3, 3};
constexpr int reserved_pp_digits = 4;

constexpr double hit_column_width = 56.0;
constexpr double group_gap = 16.0;
constexpr double pp_gap = 2.0;
constexpr double pp_suffix_raise = 7.0;
constexpr double bar_height = 4.0;
constexpr double bar_gap = 10.0;

double now_seconds() {
	using namespace std::chrono;
	return duration<double>(steady_clock::now().time_since_epoch()).count();
}

} // namespace

StatsPanel::StatsPanel(wayland::Display &display, const Theme &theme,
					   int margin, double position)
	: Panel(display, "mangosu-stats",
			ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP |
				ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT,
			margin, position),
	  theme_(theme) {}

void StatsPanel::set_state(const GameState &state) {
	double now = now_seconds();
	bool map_changed = !initialized_ || !state_.has_beatmap ||
					   !state.has_beatmap || state_.artist != state.artist ||
					   state_.title != state.title ||
					   state_.version != state.version;

	const std::array<int, 4> values = {
		state.hits.great,
		state.hits.ok,
		state.hits.meh,
		state.hits.miss,
	};
	double pp = state.pp > 0.005 ? state.pp : state.pp_fc;
	int pp_value = std::max(0, static_cast<int>(std::lround(pp)));

	for (size_t i = 0; i < hits_.size(); i++) {
		if (map_changed)
			hits_[i].reset(values[i]);
		else
			hits_[i].set(values[i], now);
	}

	if (map_changed)
		pp_.reset(pp_value);
	else
		pp_.set(pp_value, now);

	initialized_ = true;
	state_ = state;
	needs_layout_ = true;
	mark_dirty();
}

bool StatsPanel::animating() const {
	for (const render::RollingNumber &hit : hits_) {
		if (hit.animating())
			return true;
	}
	return pp_.animating();
}

void StatsPanel::build(render::Painter &painter) {
	layout_ = {};
	columns_ = {};
	if (!state_.has_beatmap)
		return;

	double scale = theme_.ui_scale;
	double padding_x = theme_.padding_x;
	double padding_y = theme_.padding_y;
	double column_width = hit_column_width * scale;
	double gap = group_gap * scale;

	const render::NumberMetrics hit_metrics =
		render::measure_number(painter, theme_.hit_count);

	// fixed columns keep the panel size stable while the counters roll; only
	// values above their reserve shrink to fit
	double x = padding_x;
	for (size_t i = 0; i < hits_.size(); i++) {
		Column &column = columns_[i];
		column.roll = &hits_[i];
		int slots = reserved_count_digits[i];
		int digits = hits_[i].digits();
		column.style = theme_.hit_count;
		if (digits > slots) {
			column.style.size *= static_cast<double>(slots) / digits;
			column.metrics = render::measure_number(painter, column.style);
		} else {
			column.metrics = hit_metrics;
		}
		column.content_width = column.metrics.cell_width * digits;
		column.center = x + column_width / 2.0;
		x += column_width;
	}

	const render::NumberMetrics pp_base_metrics =
		render::measure_number(painter, theme_.pp);
	int pp_digits = pp_.digits();
	layout_.pp_style = theme_.pp;
	if (pp_digits > reserved_pp_digits) {
		layout_.pp_style.size *=
			static_cast<double>(reserved_pp_digits) / pp_digits;
		layout_.pp_metrics = render::measure_number(painter, layout_.pp_style);
	} else {
		layout_.pp_metrics = pp_base_metrics;
	}

	double suffix_width = painter.text_width("pp", theme_.pp_suffix);
	double pp_group_width = pp_base_metrics.cell_width * reserved_pp_digits +
							pp_gap * scale + suffix_width;
	layout_.width = x + gap + pp_group_width + padding_x;
	layout_.pp_suffix_x = layout_.width - padding_x - suffix_width;
	layout_.pp_right = layout_.pp_suffix_x - pp_gap * scale;

	double bar_h = bar_height * scale;
	layout_.baseline = padding_y + pp_base_metrics.ascent;
	layout_.pp_suffix_top = layout_.baseline - pp_suffix_raise * scale -
							painter.ascent(theme_.pp_suffix);
	layout_.height =
		padding_y * 2.0 + pp_base_metrics.line_height + bar_gap * scale + bar_h;
	layout_.bar_x = padding_x;
	layout_.bar_y = layout_.height - padding_y - bar_h;
	layout_.bar_width = layout_.width - padding_x * 2.0;
	layout_.bar_height = bar_h;
	layout_.visible = true;
}

Panel::Size StatsPanel::measure(render::Painter &painter) {
	if (needs_layout_) {
		build(painter);
		needs_layout_ = false;
	}
	if (!layout_.visible)
		return {};
	return Size{.width = layout_.width, .height = layout_.height};
}

void StatsPanel::paint(render::Painter &painter, uint32_t width,
					   uint32_t height) {
	double now = now_seconds();
	for (render::RollingNumber &hit : hits_)
		hit.update(now);
	pp_.update(now);

	painter.fill_rounded_rect(0.0, 0.0, width, height, theme_.radius,
							  theme_.panel);

	const Color colors[] = {theme_.great, theme_.ok, theme_.meh, theme_.miss};
	for (size_t i = 0; i < columns_.size(); i++) {
		Column &column = columns_[i];
		if (!column.roll)
			continue;
		TextStyle style = column.style;
		style.color = colors[i];
		double right = column.center + column.content_width / 2.0;
		column.roll->draw(painter, style, column.metrics, right,
						  layout_.baseline);
	}

	pp_.draw(painter, layout_.pp_style, layout_.pp_metrics, layout_.pp_right,
			 layout_.baseline);
	painter.draw_text("pp", theme_.pp_suffix, layout_.pp_suffix_x,
					  layout_.pp_suffix_top);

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
