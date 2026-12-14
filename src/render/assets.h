#ifndef MANGOSU_RENDER_ASSETS_H
#define MANGOSU_RENDER_ASSETS_H

#include <optional>
#include <string>
#include <string_view>

namespace mangosu::render {

// finds a bundled asset directory such as "fonts" or "mods" next to the
// executable, in the source tree, or in the installed data directory
std::optional<std::string> find_asset_directory(std::string_view name);

} // namespace mangosu::render

#endif
