#include "app.h"
#include "config.h"

int main(int argc, char **argv) {
	mangosu::Config config;
	mangosu::ConfigResult result = mangosu::parse_config(config, argc, argv);
	if (result == mangosu::ConfigResult::ExitSuccess)
		return 0;
	if (result == mangosu::ConfigResult::ExitFailure)
		return 1;

	mangosu::Application application(config);
	return application.run();
}
