#include "render/color.h"
#include <cstdio>
#include <cstdlib>

namespace mangosu {

Color parse_color(const std::string &text) {
	std::string value = text;
	if (!value.empty() && value.front() == '#')
		value.erase(0, 1);

	if (value.size() != 6 && value.size() != 8) {
		std::fprintf(stderr, "mangosu: invalid color '%s', using white\n",
					 text.c_str());
		return {};
	}

	char *end = nullptr;
	unsigned long raw = std::strtoul(value.c_str(), &end, 16);
	if (!end || *end != '\0') {
		std::fprintf(stderr, "mangosu: invalid color '%s', using white\n",
					 text.c_str());
		return {};
	}
	if (value.size() == 6)
		raw = (raw << 8) | 0xFF;

	return Color{
		.r = ((raw >> 24) & 0xFF) / 255.0,
		.g = ((raw >> 16) & 0xFF) / 255.0,
		.b = ((raw >> 8) & 0xFF) / 255.0,
		.a = (raw & 0xFF) / 255.0,
	};
}

} // namespace mangosu
