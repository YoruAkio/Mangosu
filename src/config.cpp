#include "config.h"
#include <climits>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <getopt.h>
#include <sstream>
#include <string_view>
#include <sys/stat.h>
#include <toml++/toml.hpp>
#include <unistd.h>
#include <utility>

namespace mangosu {
namespace {

constexpr std::string_view default_config_text = R"(# mangosu configuration
# changes are picked up while mangosu is running

url = "ws://127.0.0.1:24050/websocket/v2"
font = "Allo"
background = "#0B0C12E6"
margin = 24
position = 0.75
scale = 1.0

[hits]
# show or hide each counter; hidden counters are removed from the layout
great = true        # 300
ok = true           # 100
meh = true          # 50
miss = true         # 0
slider_break = false
)";

void print_usage(FILE *stream) {
	std::fprintf(
		stream,
		"usage: mangosu [options]\n"
		"\n"
		"  -c, --config PATH    configuration file\n"
		"                       (default: mangosu.toml next to the "
		"executable)\n"
		"  -u, --url URL        tosu address (default "
		"ws://127.0.0.1:24050/websocket/v2)\n"
		"  -F, --font FAMILY    now playing font family (default Allo)\n"
		"  -b, --background C   panel color as #RRGGBB or #RRGGBBAA (default "
		"#0B0C12E6)\n"
		"  -m, --margin PX      distance from the screen edges (default 24)\n"
		"  -p, --position FRAC  vertical center of the stats panel (default "
		"0.75)\n"
		"  -s, --scale FACTOR   UI scale multiplier (default 1.0)\n"
		"  -h, --help           print this help\n");
}

std::string executable_dir() {
	char path[PATH_MAX];
	ssize_t length = readlink("/proc/self/exe", path, sizeof(path) - 1);
	if (length <= 0)
		return {};
	path[length] = '\0';

	std::string result(path);
	size_t slash = result.rfind('/');
	if (slash == std::string::npos)
		return {};
	return result.substr(0, slash);
}

} // namespace

ConfigResult parse_cli(CliOverrides &overrides, int argc, char **argv) {
	static const struct option options[] = {
		{"config", required_argument, nullptr, 'c'},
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
	while ((option = getopt_long(argc, argv, "hc:u:F:b:m:p:s:", options,
								 nullptr)) != -1) {
		switch (option) {
		case 'c':
			overrides.config_path = optarg;
			break;
		case 'u':
			overrides.url = optarg;
			break;
		case 'F':
			overrides.font = optarg;
			break;
		case 'b':
			overrides.background = optarg;
			break;
		case 'm':
			overrides.margin = std::atoi(optarg);
			break;
		case 'p':
			overrides.position = std::atof(optarg);
			break;
		case 's':
			overrides.ui_scale = std::atof(optarg);
			break;
		case 'h':
			print_usage(stdout);
			return ConfigResult::ExitSuccess;
		default:
			print_usage(stderr);
			return ConfigResult::ExitFailure;
		}
	}

	return ConfigResult::Ok;
}

std::string default_config_path() {
	std::string directory = executable_dir();
	if (directory.empty())
		return "mangosu.toml";
	return directory + "/mangosu.toml";
}

bool ensure_config_file(const std::string &path, std::string &error) {
	std::error_code code;
	if (std::filesystem::exists(path, code))
		return true;
	if (code) {
		error = "unable to check config " + path + ": " + code.message();
		return false;
	}

	std::filesystem::path parent = std::filesystem::path(path).parent_path();
	if (!parent.empty()) {
		std::filesystem::create_directories(parent, code);
		if (code) {
			error = "unable to create config directory " + parent.string() +
					": " + code.message();
			return false;
		}
	}

	std::ofstream file(path, std::ios::binary);
	if (!file) {
		error = "unable to create config " + path;
		return false;
	}
	file << default_config_text;
	if (!file) {
		error = "unable to write config " + path;
		return false;
	}

	std::fprintf(stderr, "mangosu: created default config at %s\n",
				 path.c_str());
	return true;
}

bool read_config_file(const std::string &path, Config &config,
					  std::string &error) {
	toml::table table;
	try {
		table = toml::parse_file(path);
	} catch (const toml::parse_error &parse_error) {
		std::ostringstream message;
		message << "invalid config " << path << ": " << parse_error;
		error = message.str();
		return false;
	} catch (const std::exception &exception) {
		error = "unable to read config " + path + ": " + exception.what();
		return false;
	}

	Config loaded;
	loaded.url = table["url"].value_or(loaded.url);
	loaded.font = table["font"].value_or(loaded.font);
	loaded.background = table["background"].value_or(loaded.background);
	loaded.margin =
		static_cast<int>(table["margin"].value_or<int64_t>(loaded.margin));
	loaded.position = table["position"].value_or(loaded.position);
	loaded.ui_scale = table["scale"].value_or(loaded.ui_scale);

	if (const toml::table *hits = table["hits"].as_table()) {
		loaded.hits.great = (*hits)["great"].value_or(loaded.hits.great);
		loaded.hits.ok = (*hits)["ok"].value_or(loaded.hits.ok);
		loaded.hits.meh = (*hits)["meh"].value_or(loaded.hits.meh);
		loaded.hits.miss = (*hits)["miss"].value_or(loaded.hits.miss);
		loaded.hits.slider_break =
			(*hits)["slider_break"].value_or(loaded.hits.slider_break);
	}

	config = std::move(loaded);
	return true;
}

void apply_cli_overrides(Config &config, const CliOverrides &overrides) {
	if (overrides.url)
		config.url = *overrides.url;
	if (overrides.font)
		config.font = *overrides.font;
	if (overrides.background)
		config.background = *overrides.background;
	if (overrides.margin)
		config.margin = *overrides.margin;
	if (overrides.position)
		config.position = *overrides.position;
	if (overrides.ui_scale)
		config.ui_scale = *overrides.ui_scale;
}

void sanitize_config(Config &config) {
	const Config defaults;
	if (config.url.empty())
		config.url = defaults.url;
	if (config.font.empty())
		config.font = defaults.font;
	if (config.background.empty())
		config.background = defaults.background;
	if (config.margin < 0)
		config.margin = 0;
	if (config.position < 0.0 || config.position > 1.0)
		config.position = defaults.position;
	if (config.ui_scale <= 0.0)
		config.ui_scale = defaults.ui_scale;
}

ConfigStamp file_stamp(const std::string &path) {
	ConfigStamp stamp;
	struct stat info;
	if (stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
		return stamp;

	stamp.modified_ns =
		static_cast<std::int64_t>(info.st_mtim.tv_sec) * 1000000000 +
		info.st_mtim.tv_nsec;
	stamp.size = info.st_size;
	stamp.valid = true;
	return stamp;
}

} // namespace mangosu
