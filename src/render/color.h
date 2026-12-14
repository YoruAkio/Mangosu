#ifndef MANGOSU_RENDER_COLOR_H
#define MANGOSU_RENDER_COLOR_H

#include <string>

namespace mangosu {

struct Color {
	double r = 1.0;
	double g = 1.0;
	double b = 1.0;
	double a = 1.0;
};

// parses #RRGGBB or #RRGGBBAA, falls back to white on invalid input
Color parse_color(const std::string &text);

} // namespace mangosu

#endif
