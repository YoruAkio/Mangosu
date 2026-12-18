#include "config.h"
#include <algorithm>
#include <cctype>
#include <climits>
#include <cmath>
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
#include <utility>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <knownfolders.h>
#include <shlobj.h>
#else
#include <unistd.h>
#endif

#ifndef MANGOSU_VERSION
#define MANGOSU_VERSION "0.5.0"
#endif

namespace mangosu {
namespace {

constexpr std::string_view default_config_text = R"(# mangosu configuration
# changes are picked up while mangosu is running

url = "ws://127.0.0.1:24050/websocket/v2"
font = "Allo"
background = "#0B0C12E6"
# display backend: auto, wayland, x11, win32, or win32_hook
backend = "auto"
# overlay mode: window = normal desktop overlay, hook = publish frames to /mangosu_overlay for libmangosu_gl.so
mode = "window"
margin = 24
scale = 1.0

# screens where the overlay is visible: false = gameplay only, true = all
# or a comma-separated list such as "menu, song_select, playing"
always_show = "playing, result"

# hide the overlay while another window is focused
hide_when_unfocused = true

[now_playing]
# centre of the title on screen, 0 = left/top edge, 1 = right/bottom edge
x = 0.5
y = 0.06
font_size = 20

[stats]
# centre of the stats panel; values are clamped so the panel stays on screen
x = 1.0
y = 0.87
hit_font_size = 20
pp_font_size = 40
pp_suffix_font_size = 30
padding_x = 12
padding_y = 10
radius = 16

[mods]
# icon size and how the mods bar sits on the stats panel
icon_size = 22
right_inset = 0
overlap = 9

[hits]
# show or hide each counter; hidden counters are removed from the layout
great = true        # 300
ok = true           # 100
meh = true          # 50
miss = true         # 0
slider_break = false
)";

void print_usage(FILE *stream) {
#ifdef _WIN32
	const char *config_path = "%APPDATA%\\mangosu\\config.toml";
#else
	const char *config_path = "~/.config/mangosu/mangosu.toml";
#endif
	std::fprintf(
		stream,
		"usage: mangosu [options]\n"
		"\n"
		"  -c, --config PATH    configuration file\n"
		"                       (default: %s)\n"
		"  -u, --url URL        tosu address (default "
		"ws://127.0.0.1:24050/websocket/v2)\n"
		"  -F, --font FAMILY    overlay font family (default Allo)\n"
		"  -b, --background C   panel color as #RRGGBB or #RRGGBBAA (default "
		"#0B0C12E6)\n"
		"  -B, --backend NAME   display backend: auto, wayland, x11, win32, or "
		"win32_hook "
		"(default auto)\n"
		"  -M, --mode MODE      overlay mode: window or hook (default window)\n"
		"  -m, --margin PX      minimum distance from the screen edges "
		"(default 24)\n"
		"  -p, --position FRAC  vertical centre of the stats panel (default "
		"0.87)\n"
		"  -s, --scale FACTOR   UI scale multiplier (default 1.0)\n"
		"  -V, --version        print version\n"
		"  -h, --help           print this help\n",
		config_path);
}

void print_version() { std::printf("mangosu %s\n", MANGOSU_VERSION); }

std::string executable_dir() {
#ifdef _WIN32
	wchar_t path[MAX_PATH];
	DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
	if (length == 0 || length >= MAX_PATH)
		return {};
	std::filesystem::path executable(path);
	return executable.parent_path().string();
#else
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
#endif
}

std::string config_home() {
#ifdef _WIN32
	PWSTR wide = nullptr;
	if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_RoamingAppData, KF_FLAG_DEFAULT,
									   nullptr, &wide)) &&
		wide) {
		std::filesystem::path path(wide);
		CoTaskMemFree(wide);
		return path.string();
	}

	const char *appdata = std::getenv("APPDATA");
	if (appdata && *appdata)
		return appdata;
	return {};
#else
	const char *xdg = std::getenv("XDG_CONFIG_HOME");
	if (xdg && *xdg && std::filesystem::path(xdg).is_absolute())
		return xdg;

	const char *home = std::getenv("HOME");
	if (home && *home)
		return std::string(home) + "/.config";
	return {};
#endif
}

std::string legacy_config_path() {
	std::string directory = executable_dir();
	if (directory.empty())
		return {};
	return directory + "/mangosu.toml";
}

double clamped_unit(double value, double fallback) {
	if (!std::isfinite(value))
		return fallback;
	return std::clamp(value, 0.0, 1.0);
}

double positive_size(double value, double fallback) {
	if (!std::isfinite(value) || value <= 0.0)
		return fallback;
	return value;
}

double non_negative(double value, double fallback) {
	if (!std::isfinite(value))
		return fallback;
	return std::max(value, 0.0);
}

std::string trim(std::string_view value) {
	size_t begin = 0;
	while (begin < value.size() &&
		   std::isspace(static_cast<unsigned char>(value[begin])))
		begin++;
	size_t end = value.size();
	while (end > begin &&
		   std::isspace(static_cast<unsigned char>(value[end - 1])))
		end--;
	return std::string(value.substr(begin, end - begin));
}

std::string normalize_screen_name(std::string_view value) {
	std::string name;
	for (unsigned char character : value) {
		if (character == '-' || std::isspace(character)) {
			if (!name.empty() && name.back() != '_')
				name.push_back('_');
			continue;
		}
		if (character == '_' && !name.empty() && name.back() == '_')
			continue;
		name.push_back(static_cast<char>(std::tolower(character)));
	}
	while (!name.empty() && name.back() == '_')
		name.pop_back();
	return name;
}

bool apply_screen(std::string_view token, AlwaysShowConfig &config,
				  std::string &error) {
	std::string name = normalize_screen_name(trim(token));
	if (name.empty())
		return true;

	if (name == "menu") {
		config.menu = true;
	} else if (name == "song_select" || name == "select_play" ||
			   name == "songselect" || name == "selectplay" ||
			   name == "select_multi" || name == "selectmulti") {
		config.song_select = true;
	} else if (name == "result" || name == "results" ||
			   name == "result_screen" || name == "resultscreen") {
		config.result = true;
	} else if (name == "playing" || name == "play" || name == "gameplay") {
		config.playing = true;
	} else if (name == "all" || name == "everything") {
		config.menu = true;
		config.song_select = true;
		config.result = true;
		config.playing = true;
		config.all = true;
	} else {
		error = "unknown screen \"" + trim(token) +
				"\" (use menu, song_select, result, playing, or all)";
		return false;
	}
	return true;
}

bool parse_screen_list(std::string_view value, AlwaysShowConfig &config,
					   std::string &error) {
	AlwaysShowConfig parsed;
	parsed.result = false;
	parsed.playing = false;

	size_t begin = 0;
	while (begin <= value.size()) {
		size_t end = value.find(',', begin);
		size_t length =
			end == std::string_view::npos ? value.size() - begin : end - begin;
		if (!apply_screen(value.substr(begin, length), parsed, error))
			return false;
		if (end == std::string_view::npos)
			break;
		begin = end + 1;
	}

	// an empty list keeps the overlay usable during gameplay
	if (!parsed.all && !parsed.menu && !parsed.song_select && !parsed.result &&
		!parsed.playing)
		parsed.playing = true;

	config = parsed;
	return true;
}

bool parse_always_show(const toml::node &node, AlwaysShowConfig &config,
					   std::string &error) {
	if (auto boolean = node.as_boolean()) {
		if (boolean->get()) {
			config = {};
			config.menu = true;
			config.song_select = true;
			config.all = true;
			config.playing = true;
		} else {
			// false stays gameplay-only even though the default adds result
			config = {};
			config.result = false;
		}
		return true;
	}
	if (auto text = node.as_string())
		return parse_screen_list(text->get(), config, error);
	if (auto array = node.as_array()) {
		AlwaysShowConfig parsed;
		parsed.result = false;
		parsed.playing = false;
		for (const auto &element : *array) {
			auto text = element.value<std::string>();
			if (!text) {
				error = "expected only screen names in the list";
				return false;
			}
			if (!apply_screen(*text, parsed, error))
				return false;
		}
		if (!parsed.all && !parsed.menu && !parsed.song_select &&
			!parsed.result && !parsed.playing)
			parsed.playing = true;
		config = parsed;
		return true;
	}

	error = "expected true, false, a comma-separated string, or an array of "
			"screen names";
	return false;
}

} // namespace

ConfigResult parse_cli(CliOverrides &overrides, int argc, char **argv) {
	static const struct option options[] = {
		{"config", required_argument, nullptr, 'c'},
		{"url", required_argument, nullptr, 'u'},
		{"font", required_argument, nullptr, 'F'},
		{"background", required_argument, nullptr, 'b'},
		{"backend", required_argument, nullptr, 'B'},
		{"mode", required_argument, nullptr, 'M'},
		{"margin", required_argument, nullptr, 'm'},
		{"position", required_argument, nullptr, 'p'},
		{"scale", required_argument, nullptr, 's'},
		{"version", no_argument, nullptr, 'V'},
		{"help", no_argument, nullptr, 'h'},
		{nullptr, 0, nullptr, 0},
	};

	int option;
	while ((option = getopt_long(argc, argv, "hc:u:F:b:B:M:m:p:s:V", options,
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
		case 'B':
			overrides.backend = optarg;
			break;
		case 'M':
			overrides.mode = optarg;
			break;
		case 'm':
			overrides.margin = std::atoi(optarg);
			break;
		case 'p':
			overrides.stats_y = std::atof(optarg);
			break;
		case 's':
			overrides.ui_scale = std::atof(optarg);
			break;
		case 'V':
			print_version();
			return ConfigResult::ExitSuccess;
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
	std::string home = config_home();
	if (!home.empty()) {
#ifdef _WIN32
		return (std::filesystem::path(home) / "mangosu" / "config.toml")
			.string();
#else
		return home + "/mangosu/mangosu.toml";
#endif
	}

	std::string directory = executable_dir();
	if (directory.empty())
		return "mangosu.toml";
	return (std::filesystem::path(directory) / "mangosu.toml").string();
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

	// keep configs made by older versions next to the executable
	std::string legacy = legacy_config_path();
	if (!legacy.empty() && path == default_config_path() &&
		std::filesystem::exists(legacy, code)) {
		std::filesystem::copy_file(legacy, path, code);
		if (code) {
			error = "unable to migrate config " + legacy + " to " + path +
					": " + code.message();
			return false;
		}
		std::fprintf(stderr, "mangosu: migrated config from %s to %s\n",
					 legacy.c_str(), path.c_str());
		return true;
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
	loaded.backend = table["backend"].value_or(loaded.backend);
	loaded.mode = table["mode"].value_or(loaded.mode);
	if (const toml::table *overlay = table["overlay"].as_table()) {
		loaded.mode = (*overlay)["mode"].value_or(loaded.mode);
	}
	loaded.margin =
		static_cast<int>(table["margin"].value_or<int64_t>(loaded.margin));
	loaded.ui_scale = table["scale"].value_or(loaded.ui_scale);

	{
		std::string backend = normalize_screen_name(loaded.backend);
		if (backend.empty())
			backend = "auto";
		if (backend != "auto" && backend != "wayland" && backend != "x11" &&
			backend != "win32" && backend != "win32_hook") {
			error = "invalid backend in " + path + ": \"" + loaded.backend +
					"\" (use auto, wayland, x11, win32, or win32_hook)";
			return false;
		}
		loaded.backend = backend;
	}

	{
		std::string mode = normalize_screen_name(loaded.mode);
		if (mode.empty())
			mode = "window";
		if (mode != "window" && mode != "hook") {
			error = "invalid mode in " + path + ": \"" + loaded.mode +
					"\" (use window or hook)";
			return false;
		}
		loaded.mode = mode;
	}

	const toml::node *visibility = table["always_show"].node();
	if (!visibility)
		visibility = table["always-show"].node();
	if (visibility &&
		!parse_always_show(*visibility, loaded.always_show, error)) {
		error = "invalid always_show in " + path + ": " + error;
		return false;
	}

	if (auto value = table["hide_when_unfocused"].value<bool>())
		loaded.hide_when_unfocused = *value;
	else if (auto value = table["hide-when-unfocused"].value<bool>())
		loaded.hide_when_unfocused = *value;

	// older configs only had the stats vertical position at the top level
	loaded.stats.y = table["position"].value_or(loaded.stats.y);

	if (const toml::table *now_playing = table["now_playing"].as_table()) {
		loaded.now_playing.x =
			(*now_playing)["x"].value_or(loaded.now_playing.x);
		loaded.now_playing.y =
			(*now_playing)["y"].value_or(loaded.now_playing.y);
		loaded.now_playing.font_size =
			(*now_playing)["font_size"].value_or(loaded.now_playing.font_size);
	}

	if (const toml::table *stats = table["stats"].as_table()) {
		loaded.stats.x = (*stats)["x"].value_or(loaded.stats.x);
		loaded.stats.y = (*stats)["y"].value_or(loaded.stats.y);
		loaded.stats.hit_font_size =
			(*stats)["hit_font_size"].value_or(loaded.stats.hit_font_size);
		loaded.stats.pp_font_size =
			(*stats)["pp_font_size"].value_or(loaded.stats.pp_font_size);
		loaded.stats.pp_suffix_font_size =
			(*stats)["pp_suffix_font_size"].value_or(
				loaded.stats.pp_suffix_font_size);
		loaded.stats.padding_x =
			(*stats)["padding_x"].value_or(loaded.stats.padding_x);
		loaded.stats.padding_y =
			(*stats)["padding_y"].value_or(loaded.stats.padding_y);
		loaded.stats.radius = (*stats)["radius"].value_or(loaded.stats.radius);
	}

	if (const toml::table *hits = table["hits"].as_table()) {
		loaded.hits.great = (*hits)["great"].value_or(loaded.hits.great);
		loaded.hits.ok = (*hits)["ok"].value_or(loaded.hits.ok);
		loaded.hits.meh = (*hits)["meh"].value_or(loaded.hits.meh);
		loaded.hits.miss = (*hits)["miss"].value_or(loaded.hits.miss);
		loaded.hits.slider_break =
			(*hits)["slider_break"].value_or(loaded.hits.slider_break);
	}

	if (const toml::table *mods = table["mods"].as_table()) {
		loaded.mods.icon_size =
			(*mods)["icon_size"].value_or(loaded.mods.icon_size);
		loaded.mods.right_inset =
			(*mods)["right_inset"].value_or(loaded.mods.right_inset);
		loaded.mods.overlap = (*mods)["overlap"].value_or(loaded.mods.overlap);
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
	if (overrides.backend)
		config.backend = *overrides.backend;
	if (overrides.mode)
		config.mode = *overrides.mode;
	if (overrides.margin)
		config.margin = *overrides.margin;
	if (overrides.stats_y)
		config.stats.y = *overrides.stats_y;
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
	config.backend = normalize_screen_name(config.backend);
	if (config.backend.empty())
		config.backend = defaults.backend;
	if (config.backend != "auto" && config.backend != "wayland" &&
		config.backend != "x11" && config.backend != "win32" &&
		config.backend != "win32_hook")
		config.backend = defaults.backend;
	config.mode = normalize_screen_name(config.mode);
	if (config.mode != "window" && config.mode != "hook")
		config.mode = defaults.mode;
	if (config.margin < 0)
		config.margin = 0;
	if (!std::isfinite(config.ui_scale) || config.ui_scale <= 0.0)
		config.ui_scale = defaults.ui_scale;

	config.now_playing.x =
		clamped_unit(config.now_playing.x, defaults.now_playing.x);
	config.now_playing.y =
		clamped_unit(config.now_playing.y, defaults.now_playing.y);
	config.now_playing.font_size = positive_size(
		config.now_playing.font_size, defaults.now_playing.font_size);

	config.stats.x = clamped_unit(config.stats.x, defaults.stats.x);
	config.stats.y = clamped_unit(config.stats.y, defaults.stats.y);
	config.stats.hit_font_size =
		positive_size(config.stats.hit_font_size, defaults.stats.hit_font_size);
	config.stats.pp_font_size =
		positive_size(config.stats.pp_font_size, defaults.stats.pp_font_size);
	config.stats.pp_suffix_font_size = positive_size(
		config.stats.pp_suffix_font_size, defaults.stats.pp_suffix_font_size);
	config.stats.padding_x =
		non_negative(config.stats.padding_x, defaults.stats.padding_x);
	config.stats.padding_y =
		non_negative(config.stats.padding_y, defaults.stats.padding_y);
	config.stats.radius =
		non_negative(config.stats.radius, defaults.stats.radius);

	config.mods.icon_size =
		positive_size(config.mods.icon_size, defaults.mods.icon_size);
	config.mods.right_inset =
		non_negative(config.mods.right_inset, defaults.mods.right_inset);
	if (!std::isfinite(config.mods.overlap))
		config.mods.overlap = defaults.mods.overlap;
}

ConfigStamp file_stamp(const std::string &path) {
	ConfigStamp stamp;
#ifdef _WIN32
	auto wide = [](const std::string &value) {
		if (value.empty())
			return std::wstring();
		int count =
			MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, nullptr, 0);
		if (count <= 0)
			return std::wstring();
		std::wstring out(static_cast<size_t>(count), L'\0');
		MultiByteToWideChar(CP_UTF8, 0, value.c_str(), -1, out.data(), count);
		if (!out.empty() && out.back() == L'\0')
			out.pop_back();
		return out;
	};

	WIN32_FILE_ATTRIBUTE_DATA data{};
	const std::wstring wide_path = wide(path);
	if (wide_path.empty() ||
		!GetFileAttributesExW(wide_path.c_str(), GetFileExInfoStandard, &data))
		return stamp;
	if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
		return stamp;

	ULARGE_INTEGER ticks{};
	ticks.LowPart = data.ftLastWriteTime.dwLowDateTime;
	ticks.HighPart = data.ftLastWriteTime.dwHighDateTime;
	stamp.modified_ns = static_cast<std::int64_t>(ticks.QuadPart) * 100;
	stamp.size = (static_cast<std::uint64_t>(data.nFileSizeHigh) << 32) |
				 data.nFileSizeLow;
	stamp.valid = true;
	return stamp;
#else
	struct stat info;
	if (stat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode))
		return stamp;
	stamp.modified_ns =
		static_cast<std::int64_t>(info.st_mtim.tv_sec) * 1000000000 +
		info.st_mtim.tv_nsec;
	stamp.size = info.st_size;
	stamp.valid = true;
	return stamp;
#endif
}

} // namespace mangosu
