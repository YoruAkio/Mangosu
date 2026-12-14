#ifndef MANGOSU_RENDER_PAINTER_H
#define MANGOSU_RENDER_PAINTER_H

#include "render/color.h"
#include "render/theme.h"
#include <cairo/cairo.h>
#include <pango/pango.h>
#include <string>
#include <string_view>

namespace mangosu::render {

// visible ink bounds of a rendered line, relative to its baseline
struct InkExtents {
	double top = 0.0;
	double bottom = 0.0;
};

class Painter {
  public:
	Painter(cairo_t *cairo, double scale);
	~Painter();
	Painter(const Painter &) = delete;
	Painter &operator=(const Painter &) = delete;

	void clear();
	void fill_rect(double x, double y, double width, double height,
				   const Color &color);
	void fill_rounded_rect(double x, double y, double width, double height,
						   double radius, const Color &color);
	void stroke_rounded_rect(double x, double y, double width, double height,
							 double radius, const Color &color,
							 double line_width);
	void fill_circle(double center_x, double center_y, double radius,
					 const Color &color);
	void draw_line(double x1, double y1, double x2, double y2,
				   const Color &color, double line_width);

	double text_width(std::string_view text, const TextStyle &style);
	double text_height(std::string_view text, const TextStyle &style);
	double line_height(const TextStyle &style);
	double ascent(const TextStyle &style);
	InkExtents ink_extents(std::string_view text, const TextStyle &style);

	// shrinks the text and appends an ellipsis until it fits max_width
	std::string fit_text(std::string_view text, const TextStyle &style,
						 double max_width);

	void draw_text(std::string_view text, const TextStyle &style, double x,
				   double top);
	void draw_text(std::string_view text, const TextStyle &style,
				   const Color &color, double x, double top);
	void draw_text_right(std::string_view text, const TextStyle &style,
						 double right, double top);
	void draw_text_centered(std::string_view text, const TextStyle &style,
							double center_x, double top);

	void draw_image(cairo_surface_t *surface, double x, double y, double width,
					double height, const Color &color);

	void clip_rect(double x, double y, double width, double height);
	void restore_state();

  private:
	void apply_style(std::string_view text, const TextStyle &style);
	void set_source(const Color &color);

	cairo_t *cairo_ = nullptr;
	PangoLayout *layout_ = nullptr;
};

} // namespace mangosu::render

#endif
