#include "overlay/stats_panel.h"
#include "render/painter.h"
#include <algorithm>
#include <chrono>
#include <cmath>

namespace mangosu {
namespace {

// great can pass 999 on long maps, the other counters rarely do
constexpr std::array<int, 5> reserved_count_digits = {4, 3, 3, 3, 3};
constexpr int reserved_pp_digits = 4;

// layout constants are authored against the default font sizes and follow the
// configured sizes through the ratios in build()
constexpr double base_hit_font_size = 20.0;
constexpr double base_pp_suffix_font_size = 30.0;
constexpr double hit_column_width = 56.0;
constexpr double group_gap = 16.0;
constexpr double pp_gap = 2.0;
constexpr double pp_suffix_raise = 7.0;
constexpr double dash_width = 14.0;
constexpr double dash_height = 4.0;
constexpr double dash_gap = 7.0;
constexpr double bar_height = 4.0;
constexpr double bar_gap = 8.0;

constexpr std::array<HitKind, 5> hit_kinds = {
	HitKind::Great, HitKind::Ok,		  HitKind::Meh,
	HitKind::Miss,	HitKind::SliderBreak,
};

double now_seconds() {
	using namespace std::chrono;
	return duration<double>(steady_clock::now().time_since_epoch()).count();
}

} // namespace

StatsPanel::StatsPanel(platform::Display &display, const Theme &theme,
					   HitVisibility visibility, int margin, double x, double y)
	: Panel(display, "mangosu-stats", margin, x, y), theme_(theme),
	  visibility_(visibility) {}

void StatsPanel::set_state(const GameState &state) {
	double now = now_seconds();
	bool map_changed = !initialized_ || !state_.has_beatmap ||
					   !state.has_beatmap || state_.artist != state.artist ||
					   state_.title != state.title ||
					   state_.version != state.version;
	// entering a play snaps to its own values; pages such as result and song
	// select roll between each other instead, including when the selected
	// beatmap changes in song select
	bool entered_game = initialized_ && state.in_game && !state_.in_game;
	bool song_select_change = initialized_ && state.in_song_select &&
							  state_.in_song_select && map_changed;
	bool reset = (map_changed && !song_select_change) || entered_game;

	const std::array<int, 5> values = {
		state.hits.great, state.hits.ok,		   state.hits.meh,
		state.hits.miss,  state.hits.slider_break,
	};
	// song select shows the selected beatmap's 100% value; tosu keeps
	// play.pp.fc from the last play, so it goes stale after changing songs
	double pp =
		state.in_song_select
			? (state.pp_fc_selected > 0.0 ? state.pp_fc_selected : state.pp_fc)
			: state.pp;
	int pp_value = std::max(0, static_cast<int>(std::lround(pp)));

	for (size_t i = 0; i < hits_.size(); i++) {
		if (reset)
			hits_[i].reset(values[i]);
		else
			hits_[i].set(values[i], now);
	}

	if (reset)
		pp_.reset(pp_value);
	else
		pp_.set(pp_value, now);

	initialized_ = true;
	state_ = state;
	needs_layout_ = true;
	mark_dirty();
}

bool StatsPanel::animating() const {
	for (size_t i = 0; i < hits_.size(); i++) {
		if (hit_visible(hit_kinds[i]) && hits_[i].animating())
			return true;
	}
	return pp_.animating();
}

bool StatsPanel::hit_visible(HitKind kind) const {
	switch (kind) {
	case HitKind::Great:
		return visibility_.great;
	case HitKind::Ok:
		return visibility_.ok;
	case HitKind::Meh:
		return visibility_.meh;
	case HitKind::Miss:
		return visibility_.miss;
	case HitKind::SliderBreak:
		return visibility_.slider_break;
	}
	return false;
}

Color StatsPanel::hit_color(const Theme &theme, HitKind kind) {
	switch (kind) {
	case HitKind::Great:
		return theme.great;
	case HitKind::Ok:
		return theme.ok;
	case HitKind::Meh:
		return theme.meh;
	case HitKind::Miss:
		return theme.miss;
	case HitKind::SliderBreak:
		return theme.slider_break;
	}
	return theme.great;
}

void StatsPanel::build(render::Painter &painter) {
	layout_ = {};
	columns_.clear();
	if (!state_.has_beatmap)
		return;

	double padding_x = theme_.padding_x;
	double padding_y = theme_.padding_y;

	// hit-only geometry follows the hit counter size; the pp suffix spacing
	// follows the suffix size so independent font sizes keep their proportions
	double hit_scale = theme_.hit_count.size / base_hit_font_size;
	double suffix_scale = theme_.pp_suffix.size / base_pp_suffix_font_size;
	double column_width = hit_column_width * hit_scale;
	double gap = group_gap * hit_scale;
	double suffix_gap = pp_gap * suffix_scale;
	double bar_h = bar_height * hit_scale;
	double bar_gap_px = bar_gap * hit_scale;
	double dash_h = dash_height * hit_scale;
	double dash_gap_px = dash_gap * hit_scale;

	const render::NumberMetrics hit_metrics =
		render::measure_number(painter, theme_.hit_count);

	// fixed columns keep the panel size stable while the counters roll; only
	// values above their reserve shrink to fit
	double x = padding_x;
	for (size_t i = 0; i < hits_.size(); i++) {
		HitKind kind = hit_kinds[i];
		if (!hit_visible(kind))
			continue;

		Column column;
		column.roll = &hits_[i];
		column.color = hit_color(theme_, kind);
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
		columns_.push_back(column);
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
							suffix_gap + suffix_width;
	if (!columns_.empty())
		x += gap;
	layout_.width = x + pp_group_width + padding_x;
	layout_.pp_suffix_x = layout_.width - padding_x - suffix_width;
	layout_.pp_right = layout_.pp_suffix_x - suffix_gap;

	// the whole content band (pp ink, hit numbers with their accent bars and
	// the progress bar) is centered in the panel; pp and the hit numbers share
	// one optical centre instead of one baseline
	const render::InkExtents hit_ink =
		painter.ink_extents("0", theme_.hit_count);
	const render::InkExtents pp_ink =
		painter.ink_extents("0", layout_.pp_style);
	double hit_text_height =
		columns_.empty() ? 0.0
						 : hit_ink.bottom - hit_ink.top + dash_gap_px + dash_h;
	double pp_height = pp_ink.bottom - pp_ink.top;
	double text_height = std::max(hit_text_height, pp_height);
	double content_height =
		text_height + (columns_.empty() ? 0.0 : bar_gap_px + bar_h);

	double body_height = std::max(pp_base_metrics.line_height, hit_text_height);
	layout_.height = padding_y * 2.0 + body_height + bar_gap_px + bar_h;
	double content_top = (layout_.height - content_height) / 2.0;
	double hit_top = content_top + (text_height - hit_text_height) / 2.0;
	double pp_top = content_top + (text_height - pp_height) / 2.0;

	layout_.baseline = hit_top - hit_ink.top;
	layout_.pp_baseline = pp_top - pp_ink.top;
	layout_.pp_suffix_top = layout_.pp_baseline -
							pp_suffix_raise * suffix_scale -
							painter.ascent(theme_.pp_suffix);
	layout_.dash_y = hit_top + (hit_ink.bottom - hit_ink.top) + dash_gap_px;
	layout_.dash_width = dash_width * hit_scale;
	layout_.dash_height = dash_h;
	layout_.bar_x = padding_x;
	layout_.bar_y = content_top + text_height + bar_gap_px;
	layout_.bar_width = column_width * static_cast<double>(columns_.size());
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

	for (Column &column : columns_) {
		if (!column.roll)
			continue;
		double right = column.center + column.content_width / 2.0;
		column.roll->draw(painter, column.style, column.metrics, right,
						  layout_.baseline);
		painter.fill_rounded_rect(column.center - layout_.dash_width / 2.0,
								  layout_.dash_y, layout_.dash_width,
								  layout_.dash_height,
								  layout_.dash_height / 2.0, column.color);
	}

	pp_.draw(painter, layout_.pp_style, layout_.pp_metrics, layout_.pp_right,
			 layout_.pp_baseline);
	painter.draw_text("pp", theme_.pp_suffix, layout_.pp_suffix_x,
					  layout_.pp_suffix_top);

	if (layout_.bar_width <= 0.0)
		return;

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
