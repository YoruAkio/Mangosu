#include "render/fonts.h"
#include "render/assets.h"
#include <cstdio>
#include <cstdlib>
#include <fontconfig/fontconfig.h>
#include <string>

namespace mangosu::render {
namespace {

bool add_font_dir(const std::string &directory) {
	return FcConfigAppFontAddDir(
			   FcConfigGetCurrent(),
			   reinterpret_cast<const FcChar8 *>(directory.c_str())) == FcTrue;
}

} // namespace

bool load_bundled_fonts() {
	FcInit();

	const char *configured = std::getenv("MANGOSU_FONT_DIR");
	if (configured && *configured && add_font_dir(configured))
		return true;

	auto directory = find_asset_directory("fonts");
	if (directory && add_font_dir(*directory))
		return true;

	std::fprintf(stderr, "mangosu: bundled fonts not found, falling back "
						 "to system fonts\n");
	return false;
}

} // namespace mangosu::render
