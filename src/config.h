#ifndef MANGOSU_CONFIG_H
#define MANGOSU_CONFIG_H

#include <cstdint>
#include <optional>
#include <string>

namespace mangosu {

struct HitVisibility {
	bool great = true;
	bool ok = true;
	bool meh = true;
	bool miss = true;
	bool slider_break = false;
	bool operator==(const HitVisibility &) const = default;
};

struct NowPlayingConfig {
	double x = 0.5;
	double y = 0.06;
	double font_size = 20.0;
	bool operator==(const NowPlayingConfig &) const = default;
};

struct StatsConfig {
	double x = 1.0;
	double y = 0.87;
	double hit_font_size = 20.0;
	double pp_font_size = 40.0;
	double pp_suffix_font_size = 30.0;
	double padding_x = 12.0;
	double padding_y = 10.0;
	double radius = 16.0;
	bool operator==(const StatsConfig &) const = default;
};

struct ModsConfig {
	double icon_size = 22.0;
	double right_inset = 0.0;
	double overlap = 9.0;
	bool operator==(const ModsConfig &) const = default;
};

struct AlwaysShowConfig {
	bool menu = false;
	bool song_select = false;
	bool result = true;
	bool playing = true;
	bool all = false;
	bool operator==(const AlwaysShowConfig &) const = default;
};

struct Config {
	std::string url = "ws://127.0.0.1:24050/websocket/v2";
	std::string font = "Allo";
	std::string background = "#0B0C12E6";
	std::string backend = "auto";
	std::string mode = "window"; // window, hook
	int margin = 24;
	double ui_scale = 1.0;
	AlwaysShowConfig always_show;
	bool hide_when_unfocused = true;
	NowPlayingConfig now_playing;
	StatsConfig stats;
	ModsConfig mods;
	HitVisibility hits;
	bool operator==(const Config &) const = default;
};

struct CliOverrides {
	std::string config_path;
	std::optional<std::string> url;
	std::optional<std::string> font;
	std::optional<std::string> background;
	std::optional<std::string> backend;
	std::optional<std::string> mode;
	std::optional<int> margin;
	std::optional<double> stats_y;
	std::optional<double> ui_scale;
};

struct ConfigStamp {
	std::int64_t modified_ns = 0;
	std::int64_t size = 0;
	bool valid = false;
	bool operator==(const ConfigStamp &) const = default;
};

enum class ConfigResult { Ok, ExitSuccess, ExitFailure };

ConfigResult parse_cli(CliOverrides &overrides, int argc, char **argv);

std::string default_config_path();
bool ensure_config_file(const std::string &path, std::string &error);
bool read_config_file(const std::string &path, Config &config,
					  std::string &error);
void apply_cli_overrides(Config &config, const CliOverrides &overrides);
void sanitize_config(Config &config);
ConfigStamp file_stamp(const std::string &path);

} // namespace mangosu

#endif
