#ifndef MANGOSU_OVERLAY_STATS_PANEL_H
#define MANGOSU_OVERLAY_STATS_PANEL_H

#include "overlay/panel.h"
#include "render/theme.h"
#include "tosu/game_state.h"
#include <string>
#include <vector>

namespace mangosu {

class StatsPanel : public Panel {
  public:
	StatsPanel(wayland::Display &display, const Theme &theme, int margin,
			   double position);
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
		double row_top = 0.0;
		double column_width = 0.0;
		double divider_x = 0.0;
		double divider_top = 0.0;
		double divider_height = 0.0;
		double pp_x = 0.0;
		double bar_x = 0.0;
		double bar_y = 0.0;
		double bar_width = 0.0;
		double bar_height = 0.0;
		std::vector<std::string> numbers;
		std::string pp_text;
	};

	void build(render::Painter &painter);

	const Theme &theme_;
	GameState state_;
	Layout layout_;
};

} // namespace mangosu

#endif
