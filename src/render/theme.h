#ifndef MANGOSU_RENDER_THEME_H
#define MANGOSU_RENDER_THEME_H

#include "config.h"
#include "render/color.h"
#include <string>

namespace mangosu {

enum class FontWeight { Regular, Medium, SemiBold, Bold };

struct TextStyle {
	std::string family;
	double size = 14.0;
	FontWeight weight = FontWeight::Regular;
	Color color;
	bool tabular = false;
};

struct Theme {
	TextStyle now_playing;
	TextStyle hit_count;
	TextStyle pp;
	TextStyle pp_suffix;

	Color panel;
	Color great;
	Color ok;
	Color meh;
	Color miss;
	Color slider_break;
	Color progress_track;
	Color progress_fill;

	double radius = 16.0;
	double padding_x = 12.0;
	double padding_y = 12.0;
	double ui_scale = 1.0;

	static Theme from_config(const Config &config);
};

} // namespace mangosu

#endif
