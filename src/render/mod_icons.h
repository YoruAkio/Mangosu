#ifndef MANGOSU_RENDER_MOD_ICONS_H
#define MANGOSU_RENDER_MOD_ICONS_H

#include <cairo/cairo.h>
#include <string_view>

namespace mangosu::render {

// returns the bundled white icon for a mod acronym, or nullptr when the mod
// has no icon
cairo_surface_t *mod_icon(std::string_view acronym);

} // namespace mangosu::render

#endif
