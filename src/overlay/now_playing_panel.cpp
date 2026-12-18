#include "overlay/now_playing_panel.h"
#include "render/painter.h"
#include "util/format.h"
#include <algorithm>

namespace mangosu {

NowPlayingPanel::NowPlayingPanel(platform::Display &display, const Theme &theme,
								 int margin, double x, double y)
	: Panel(display, "mangosu-now-playing", margin, x, y), theme_(theme) {}

void NowPlayingPanel::set_state(const GameState &state) {
	state_ = state;
	mark_dirty();
}

void NowPlayingPanel::build(render::Painter &painter) {
	layout_ = {};
	if (!state_.has_beatmap || state_.title.empty())
		return;

	std::string text = state_.artist.empty()
						   ? state_.title
						   : state_.artist + " - " + state_.title;
	if (!state_.version.empty())
		text += " [ " + state_.version + " ]";
	if (state_.stars > 0.0)
		text += " ( " + format_decimal(state_.stars) + "\xE2\x98\x85 )";

	// keep the line inside the space left and right of its requested centre;
	// near an edge the panel clamps, so fall back to the full width
	double screen = screen_width();
	double centre = screen * position_x();
	double edge = std::min(centre, screen - centre);
	double max_width = screen * 0.9;
	if (edge > margin()) {
		max_width = std::min(max_width, 2.0 * (edge - margin()));
	}
	layout_.text = painter.fit_text(text, theme_.now_playing, max_width);
	if (layout_.text.empty())
		return;

	layout_.width = painter.text_width(layout_.text, theme_.now_playing);
	layout_.height = painter.line_height(theme_.now_playing);
	layout_.visible = true;
}

Panel::Size NowPlayingPanel::measure(render::Painter &painter) {
	build(painter);
	if (!layout_.visible)
		return {};
	return Size{.width = layout_.width, .height = layout_.height};
}

void NowPlayingPanel::paint(render::Painter &painter, uint32_t, uint32_t) {
	painter.draw_text(layout_.text, theme_.now_playing, 0.0, 0.0);
}

} // namespace mangosu
