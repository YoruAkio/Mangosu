#include "render/theme.h"

namespace mangosu {

Theme Theme::from_config(const Config &config) {
	Theme theme;
	double scale = config.ui_scale > 0.0 ? config.ui_scale : 1.0;

	theme.panel = parse_color(config.background);
	theme.great = Color{0.384, 0.78, 1.0, 1.0};
	theme.ok = Color{0.482, 0.89, 0.545, 1.0};
	theme.meh = Color{0.969, 0.796, 0.31, 1.0};
	theme.miss = Color{0.957, 0.376, 0.416, 1.0};
	theme.slider_break = Color{0.71, 0.48, 0.94, 1.0};
	theme.progress_track = Color{1.0, 1.0, 1.0, 0.14};
	theme.progress_fill = Color{1.0, 1.0, 1.0, 0.85};

	theme.radius = config.stats.radius * scale;
	theme.padding_x = config.stats.padding_x * scale;
	theme.padding_y = config.stats.padding_y * scale;

	Color bright{0.96, 0.965, 0.98, 1.0};
	theme.now_playing = TextStyle{
		.family = config.font,
		.size = config.now_playing.font_size * scale,
		.weight = FontWeight::SemiBold,
		.color = bright,
	};
	theme.hit_count = TextStyle{
		.family = config.font,
		.size = config.stats.hit_font_size * scale,
		.weight = FontWeight::Bold,
		.color = bright,
		.tabular = true,
	};
	theme.pp = TextStyle{
		.family = config.font,
		.size = config.stats.pp_font_size * scale,
		.weight = FontWeight::Bold,
		.color = bright,
		.tabular = true,
	};
	theme.pp_suffix = TextStyle{
		.family = config.font,
		.size = config.stats.pp_suffix_font_size * scale,
		.weight = FontWeight::Bold,
		.color = bright,
	};
	return theme;
}

} // namespace mangosu
