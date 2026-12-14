#include "overlay/now_playing_panel.h"
#include "render/painter.h"
#include "util/format.h"

namespace mangosu {

NowPlayingPanel::NowPlayingPanel(wayland::Display &display, const Theme &theme,
								 int margin)
	: Panel(display, "mangosu-now-playing", ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP,
			margin, -1.0),
	  theme_(theme) {}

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

	layout_.text =
		painter.fit_text(text, theme_.now_playing, screen_width() * 0.9);
	if (layout_.text.empty())
		return;

	layout_.width = painter.text_width(layout_.text, theme_.now_playing) +
					2.0 * theme_.ui_scale;
	layout_.height =
		painter.line_height(theme_.now_playing) + 2.0 * theme_.ui_scale;
	layout_.visible = true;
}

Panel::Size NowPlayingPanel::measure(render::Painter &painter) {
	build(painter);
	if (!layout_.visible)
		return {};
	return Size{.width = layout_.width, .height = layout_.height};
}

void NowPlayingPanel::paint(render::Painter &painter, uint32_t, uint32_t) {
	double scale = theme_.ui_scale;
	TextStyle shadow = theme_.now_playing;
	shadow.color = Color{0.0, 0.0, 0.0, 0.45};
	painter.draw_text(layout_.text, shadow, 1.0 * scale, 1.5 * scale);
	painter.draw_text(layout_.text, theme_.now_playing, 0.0, 0.0);
}

} // namespace mangosu
