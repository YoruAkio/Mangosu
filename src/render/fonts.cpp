#include "render/fonts.h"
#include <climits>
#include <cstdio>
#include <cstdlib>
#include <fontconfig/fontconfig.h>
#include <string>
#include <unistd.h>
#include <vector>

namespace mangosu::render {
namespace {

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

bool add_font_dir(const std::string &directory) {
	return FcConfigAppFontAddDir(
			   FcConfigGetCurrent(),
			   reinterpret_cast<const FcChar8 *>(directory.c_str())) == FcTrue;
}

} // namespace

bool load_bundled_fonts() {
	FcInit();

	std::vector<std::string> candidates;
	const char *configured = std::getenv("MANGOSU_FONT_DIR");
	if (configured && *configured)
		candidates.emplace_back(configured);

	candidates.emplace_back("assets/fonts");

	std::string executable = executable_dir();
	if (!executable.empty()) {
		candidates.push_back(executable + "/assets/fonts");
		candidates.push_back(executable + "/../assets/fonts");
		candidates.push_back(executable + "/../share/mangosu/assets/fonts");
	}

#ifdef MANGOSU_FONT_DIR
	candidates.emplace_back(MANGOSU_FONT_DIR);
#endif

	for (const std::string &directory : candidates) {
		if (add_font_dir(directory))
			return true;
	}

	std::fprintf(stderr, "mangosu: bundled Allo fonts not found, falling back "
						 "to system fonts\n");
	return false;
}

} // namespace mangosu::render
