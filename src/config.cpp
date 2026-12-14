#include "config.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <getopt.h>

namespace mangosu {
namespace {

void print_usage(FILE *stream) {
	std::fprintf(
		stream,
		"usage: mangosu [options]\n"
		"\n"
		"  -u, --url URL        tosu address (default "
		"ws://127.0.0.1:24050/websocket/v2)\n"
		"  -F, --font FAMILY    pango font family (default Allo)\n"
		"  -b, --background C   panel color as #RRGGBB or #RRGGBBAA (default "
		"#0B0C12B8)\n"
		"  -m, --margin PX      distance from the screen edges (default 24)\n"
		"  -p, --position FRAC  vertical center of the stats panel (default "
		"0.75)\n"
		"  -s, --scale FACTOR   UI scale multiplier (default 1.0)\n"
		"  -h, --help           print this help\n");
}

} // namespace

ConfigResult parse_config(Config &config, int argc, char **argv) {
	static const struct option options[] = {
		{"url", required_argument, nullptr, 'u'},
		{"font", required_argument, nullptr, 'F'},
		{"background", required_argument, nullptr, 'b'},
		{"margin", required_argument, nullptr, 'm'},
		{"position", required_argument, nullptr, 'p'},
		{"scale", required_argument, nullptr, 's'},
		{"help", no_argument, nullptr, 'h'},
		{nullptr, 0, nullptr, 0},
	};

	int option;
	while ((option = getopt_long(argc, argv, "hu:F:b:m:p:s:", options,
								 nullptr)) != -1) {
		switch (option) {
		case 'u':
			config.url = optarg;
			break;
		case 'F':
			config.font = optarg;
			break;
		case 'b':
			config.background = optarg;
			break;
		case 'm':
			config.margin = std::atoi(optarg);
			break;
		case 'p':
			config.position = std::atof(optarg);
			break;
		case 's':
			config.ui_scale = std::atof(optarg);
			break;
		case 'h':
			print_usage(stdout);
			return ConfigResult::ExitSuccess;
		default:
			print_usage(stderr);
			return ConfigResult::ExitFailure;
		}
	}

	if (config.margin < 0)
		config.margin = 0;
	if (config.position < 0.0 || config.position > 1.0)
		config.position = 0.75;
	if (config.ui_scale <= 0.0)
		config.ui_scale = 1.0;

	return ConfigResult::Ok;
}

} // namespace mangosu
