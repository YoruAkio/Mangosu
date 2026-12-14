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
	TextStyle mod_label;

	Color panel;
	Color mod_panel;
	Color mod_icon;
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
	double mod_icon_size = 22.0;
	double mod_padding = 6.0;
	double mod_gap = 6.0;
	double mod_right_inset = 0.0;
	double mod_overlap = 9.0;

	static Theme from_config(const Config &config);
};

} // namespace mangosu

#endif
