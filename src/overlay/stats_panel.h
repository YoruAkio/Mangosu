#ifndef MANGOSU_OVERLAY_STATS_PANEL_H
#define MANGOSU_OVERLAY_STATS_PANEL_H

#include "config.h"
#include "overlay/panel.h"
#include "render/rolling_number.h"
#include "render/theme.h"
#include "tosu/game_state.h"
#include <array>
#include <vector>

namespace mangosu {

enum class HitKind { Great, Ok, Meh, Miss, SliderBreak };

class StatsPanel : public Panel {
  public:
	StatsPanel(platform::Display &display, const Theme &theme,
			   HitVisibility visibility, int margin, double x, double y);
	void set_state(const GameState &state);
	bool animating() const;

  protected:
	Size measure(render::Painter &painter) override;
	void paint(render::Painter &painter, uint32_t width,
			   uint32_t height) override;

  private:
	struct Column {
		render::RollingNumber *roll = nullptr;
		TextStyle style;
		render::NumberMetrics metrics;
		Color color;
		double center = 0.0;
		double content_width = 0.0;
	};

	struct Layout {
		bool visible = false;
		double width = 0.0;
		double height = 0.0;
		double baseline = 0.0;
		double pp_baseline = 0.0;
		double pp_right = 0.0;
		double pp_suffix_x = 0.0;
		double pp_suffix_top = 0.0;
		double dash_y = 0.0;
		double dash_width = 0.0;
		double dash_height = 0.0;
		double bar_x = 0.0;
		double bar_y = 0.0;
		double bar_width = 0.0;
		double bar_height = 0.0;
		TextStyle pp_style;
		render::NumberMetrics pp_metrics;
	};

	void build(render::Painter &painter);
	bool hit_visible(HitKind kind) const;
	static Color hit_color(const Theme &theme, HitKind kind);

	const Theme &theme_;
	HitVisibility visibility_;
	GameState state_;
	std::array<render::RollingNumber, 5> hits_;
	render::RollingNumber pp_;
	std::vector<Column> columns_;
	Layout layout_;
	bool needs_layout_ = true;
	bool initialized_ = false;
};

} // namespace mangosu

#endif
