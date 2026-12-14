#ifndef MANGOSU_RENDER_FONTS_H
#define MANGOSU_RENDER_FONTS_H

namespace mangosu::render {

// registers the bundled Allo fonts with fontconfig, returns false when the
// font directory could not be found or loaded
bool load_bundled_fonts();

} // namespace mangosu::render

#endif
