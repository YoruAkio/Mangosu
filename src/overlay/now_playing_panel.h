#ifndef MANGOSU_OVERLAY_NOW_PLAYING_PANEL_H
#define MANGOSU_OVERLAY_NOW_PLAYING_PANEL_H

#include "overlay/panel.h"
#include "render/theme.h"
#include "tosu/game_state.h"
#include <string>

namespace mangosu {

class NowPlayingPanel : public Panel {
  public:
	NowPlayingPanel(platform::Display &display, const Theme &theme, int margin,
					double x, double y);
	void set_state(const GameState &state);

  protected:
	Size measure(render::Painter &painter) override;
	void paint(render::Painter &painter, uint32_t width,
			   uint32_t height) override;

  private:
	struct Layout {
		bool visible = false;
		double width = 0.0;
		double height = 0.0;
		std::string text;
	};

	void build(render::Painter &painter);

	const Theme &theme_;
	GameState state_;
	Layout layout_;
};

} // namespace mangosu

#endif
