#include "render/theme.h"

namespace mangosu {

Theme Theme::from_config(const Config &config) {
	Theme theme;
	double scale = config.ui_scale > 0.1 ? config.ui_scale : 1.0;
	theme.ui_scale = scale;

	theme.panel = parse_color(config.background);
	theme.great = Color{0.384, 0.78, 1.0, 1.0};
	theme.ok = Color{0.482, 0.89, 0.545, 1.0};
	theme.meh = Color{0.969, 0.796, 0.31, 1.0};
	theme.miss = Color{0.957, 0.376, 0.416, 1.0};
	theme.slider_break = Color{0.71, 0.48, 0.94, 1.0};
	theme.progress_track = Color{1.0, 1.0, 1.0, 0.14};
	theme.progress_fill = Color{1.0, 1.0, 1.0, 0.85};

	theme.radius = 16.0 * scale;
	theme.padding_x = 12.0 * scale;
	theme.padding_y = 10.0 * scale;

	Color bright{0.96, 0.965, 0.98, 1.0};
	theme.now_playing = TextStyle{
		.family = config.font,
		.size = 22.0 * scale,
		.weight = FontWeight::SemiBold,
		.color = bright,
	};
	theme.hit_count = TextStyle{
		.family = "Poppins",
		.size = 20.0 * scale,
		.weight = FontWeight::Bold,
		.color = bright,
		.tabular = true,
	};
	theme.pp = TextStyle{
		.family = "Poppins",
		.size = 40.0 * scale,
		.weight = FontWeight::Bold,
		.color = bright,
		.tabular = true,
	};
	theme.pp_suffix = TextStyle{
		.family = "Poppins",
		.size = 30.0 * scale,
		.weight = FontWeight::Bold,
		.color = bright,
	};
	return theme;
}

} // namespace mangosu
