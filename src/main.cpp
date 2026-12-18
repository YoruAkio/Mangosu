#include "app.h"
#include "config.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>

int main(int argc, char **argv) {
	mangosu::CliOverrides overrides;
	mangosu::ConfigResult result = mangosu::parse_cli(overrides, argc, argv);
	if (result == mangosu::ConfigResult::ExitSuccess)
		return 0;
	if (result == mangosu::ConfigResult::ExitFailure)
		return 1;

	std::string path = overrides.config_path.empty()
						   ? mangosu::default_config_path()
						   : overrides.config_path;
	std::string error;
	if (!mangosu::ensure_config_file(path, error))
		std::fprintf(stderr, "mangosu: %s\n", error.c_str());

	mangosu::Config config;
	if (!mangosu::read_config_file(path, config, error))
		std::fprintf(stderr, "mangosu: %s\n", error.c_str());
	mangosu::apply_cli_overrides(config, overrides);
	mangosu::sanitize_config(config);
	if (overrides.backend) {
		std::string requested = *overrides.backend;
		for (char &character : requested)
			character = static_cast<char>(
				std::tolower(static_cast<unsigned char>(character)));
		if (config.backend != requested) {
			std::fprintf(
				stderr,
				"mangosu: unknown backend \"%s\" (use auto, wayland, or x11)\n",
				overrides.backend->c_str());
			return 1;
		}
	}
	if (overrides.mode) {
		std::string requested = *overrides.mode;
		for (char &character : requested)
			character = static_cast<char>(
				std::tolower(static_cast<unsigned char>(character)));
		if (config.mode != requested) {
			std::fprintf(stderr,
						 "mangosu: unknown mode \"%s\" (use window or hook)\n",
						 overrides.mode->c_str());
			return 1;
		}
	}

	mangosu::Application application(config, std::move(overrides),
									 std::move(path));
	return application.run();
}
