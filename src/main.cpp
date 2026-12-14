#include "app.h"
#include "config.h"
#include <cstdio>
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

	mangosu::Application application(config, std::move(overrides),
									 std::move(path));
	return application.run();
}
