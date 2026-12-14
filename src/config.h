#ifndef MANGOSU_CONFIG_H
#define MANGOSU_CONFIG_H

#include <string>

namespace mangosu {

struct Config {
	std::string url = "ws://127.0.0.1:24050/websocket/v2";
	std::string font = "Allo";
	std::string background = "#0B0C12E6";
	int margin = 24;
	double position = 0.75;
	double ui_scale = 1.0;
};

enum class ConfigResult { Ok, ExitSuccess, ExitFailure };

ConfigResult parse_config(Config &config, int argc, char **argv);

} // namespace mangosu

#endif
