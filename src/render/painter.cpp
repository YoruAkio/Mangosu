#include "render/painter.h"
#include <algorithm>
#include <cmath>
#include <pango/pangocairo.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace mangosu::render {
namespace {

PangoWeight to_pango_weight(FontWeight weight) {
	switch (weight) {
	case FontWeight::Medium:
		return PANGO_WEIGHT_MEDIUM;
	case FontWeight::SemiBold:
		return PANGO_WEIGHT_SEMIBOLD;
	case FontWeight::Bold:
		return PANGO_WEIGHT_BOLD;
	default:
		return PANGO_WEIGHT_NORMAL;
	}
}

void remove_last_codepoint(std::string &text) {
	while (!text.empty() &&
		   (static_cast<unsigned char>(text.back()) & 0xC0) == 0x80)
		text.pop_back();
	if (!text.empty())
		text.pop_back();
}

} // namespace

Painter::Painter(cairo_t *cairo, double scale) : cairo_(cairo) {
	cairo_save(cairo_);
	cairo_scale(cairo_, scale, scale);

	cairo_font_options_t *options = cairo_font_options_create();
	cairo_font_options_set_antialias(options, CAIRO_ANTIALIAS_GRAY);
	cairo_font_options_set_hint_style(options, CAIRO_HINT_STYLE_SLIGHT);
	cairo_font_options_set_hint_metrics(options, CAIRO_HINT_METRICS_ON);
	cairo_set_font_options(cairo_, options);
	cairo_font_options_destroy(options);

	layout_ = pango_cairo_create_layout(cairo_);
}

Painter::~Painter() {
	if (layout_)
		g_object_unref(layout_);
	cairo_restore(cairo_);
}

void Painter::set_source(const Color &color) {
	cairo_set_source_rgba(cairo_, color.r, color.g, color.b, color.a);
}

void Painter::clear() {
	cairo_save(cairo_);
	cairo_set_operator(cairo_, CAIRO_OPERATOR_CLEAR);
	cairo_paint(cairo_);
	cairo_restore(cairo_);
}

void Painter::fill_rect(double x, double y, double width, double height,
						const Color &color) {
	set_source(color);
	cairo_rectangle(cairo_, x, y, width, height);
	cairo_fill(cairo_);
}

void Painter::fill_rounded_rect(double x, double y, double width, double height,
								double radius, const Color &color) {
	double r = std::min({radius, width / 2.0, height / 2.0});
	set_source(color);
	cairo_new_sub_path(cairo_);
	cairo_arc(cairo_, x + width - r, y + r, r, -M_PI / 2.0, 0.0);
	cairo_arc(cairo_, x + width - r, y + height - r, r, 0.0, M_PI / 2.0);
	cairo_arc(cairo_, x + r, y + height - r, r, M_PI / 2.0, M_PI);
	cairo_arc(cairo_, x + r, y + r, r, M_PI, 3.0 * M_PI / 2.0);
	cairo_close_path(cairo_);
	cairo_fill(cairo_);
}

void Painter::stroke_rounded_rect(double x, double y, double width,
								  double height, double radius,
								  const Color &color, double line_width) {
	double r = std::min({radius, width / 2.0, height / 2.0});
	set_source(color);
	cairo_set_line_width(cairo_, line_width);
	cairo_new_sub_path(cairo_);
	cairo_arc(cairo_, x + width - r, y + r, r, -M_PI / 2.0, 0.0);
	cairo_arc(cairo_, x + width - r, y + height - r, r, 0.0, M_PI / 2.0);
	cairo_arc(cairo_, x + r, y + height - r, r, M_PI / 2.0, M_PI);
	cairo_arc(cairo_, x + r, y + r, r, M_PI, 3.0 * M_PI / 2.0);
	cairo_close_path(cairo_);
	cairo_stroke(cairo_);
}

void Painter::fill_circle(double center_x, double center_y, double radius,
						  const Color &color) {
	set_source(color);
	cairo_arc(cairo_, center_x, center_y, radius, 0.0, 2.0 * M_PI);
	cairo_fill(cairo_);
}

void Painter::draw_line(double x1, double y1, double x2, double y2,
						const Color &color, double line_width) {
	set_source(color);
	cairo_set_line_width(cairo_, line_width);
	cairo_set_line_cap(cairo_, CAIRO_LINE_CAP_ROUND);
	cairo_move_to(cairo_, x1, y1);
	cairo_line_to(cairo_, x2, y2);
	cairo_stroke(cairo_);
}

void Painter::apply_style(std::string_view text, const TextStyle &style) {
	PangoFontDescription *description = pango_font_description_new();
	pango_font_description_set_family(description, style.family.c_str());
	pango_font_description_set_absolute_size(description,
											 style.size * PANGO_SCALE);
	pango_font_description_set_weight(description,
									  to_pango_weight(style.weight));
	pango_layout_set_font_description(layout_, description);
	pango_font_description_free(description);

	pango_layout_set_text(layout_, text.data(), static_cast<int>(text.size()));
	pango_layout_set_width(layout_, -1);
	pango_layout_set_ellipsize(layout_, PANGO_ELLIPSIZE_NONE);
	if (style.tabular) {
		PangoAttrList *attributes = pango_attr_list_new();
		pango_attr_list_insert(attributes,
							   pango_attr_font_features_new("tnum"));
		pango_layout_set_attributes(layout_, attributes);
		pango_attr_list_unref(attributes);
	} else {
		pango_layout_set_attributes(layout_, nullptr);
	}
}

double Painter::text_width(std::string_view text, const TextStyle &style) {
	apply_style(text, style);
	int width = 0;
	pango_layout_get_pixel_size(layout_, &width, nullptr);
	return width;
}

double Painter::text_height(std::string_view text, const TextStyle &style) {
	apply_style(text, style);
	int height = 0;
	pango_layout_get_pixel_size(layout_, nullptr, &height);
	return height;
}

double Painter::line_height(const TextStyle &style) {
	return text_height("Ag", style);
}

double Painter::ascent(const TextStyle &style) {
	apply_style("0", style);
	return pango_layout_get_baseline(layout_) /
		   static_cast<double>(PANGO_SCALE);
}

InkExtents Painter::ink_extents(std::string_view text, const TextStyle &style) {
	apply_style(text, style);
	PangoRectangle ink;
	pango_layout_get_pixel_extents(layout_, &ink, nullptr);
	double baseline =
		pango_layout_get_baseline(layout_) / static_cast<double>(PANGO_SCALE);
	return {
		.top = static_cast<double>(ink.y) - baseline,
		.bottom = static_cast<double>(ink.y + ink.height) - baseline,
	};
}

std::string Painter::fit_text(std::string_view text, const TextStyle &style,
							  double max_width) {
	std::string result(text);
	if (max_width <= 0.0 || text_width(result, style) <= max_width)
		return result;

	const std::string ellipsis = "\xE2\x80\xA6";
	while (!result.empty()) {
		remove_last_codepoint(result);
		if (text_width(result + ellipsis, style) <= max_width)
			return result + ellipsis;
	}
	return result;
}

void Painter::draw_text(std::string_view text, const TextStyle &style, double x,
						double top) {
	draw_text(text, style, style.color, x, top);
}

void Painter::draw_text(std::string_view text, const TextStyle &style,
						const Color &color, double x, double top) {
	apply_style(text, style);
	set_source(color);
	cairo_move_to(cairo_, x, top);
	pango_cairo_show_layout(cairo_, layout_);
}

void Painter::draw_text_right(std::string_view text, const TextStyle &style,
							  double right, double top) {
	double width = text_width(text, style);
	draw_text(text, style, right - width, top);
}

void Painter::draw_text_centered(std::string_view text, const TextStyle &style,
								 double center_x, double top) {
	double width = text_width(text, style);
	draw_text(text, style, center_x - width / 2.0, top);
}

void Painter::draw_image(cairo_surface_t *surface, double x, double y,
						 double width, double height, const Color &color) {
	if (!surface || width <= 0.0 || height <= 0.0)
		return;

	int image_width = cairo_image_surface_get_width(surface);
	int image_height = cairo_image_surface_get_height(surface);
	if (image_width <= 0 || image_height <= 0)
		return;

	cairo_save(cairo_);
	cairo_translate(cairo_, x, y);
	cairo_scale(cairo_, width / image_width, height / image_height);

	cairo_pattern_t *pattern = cairo_pattern_create_for_surface(surface);
	cairo_pattern_set_filter(pattern, CAIRO_FILTER_BEST);
	cairo_pattern_set_extend(pattern, CAIRO_EXTEND_PAD);
	set_source(color);
	cairo_mask(cairo_, pattern);
	cairo_pattern_destroy(pattern);
	cairo_restore(cairo_);
}

void Painter::clip_rect(double x, double y, double width, double height) {
	cairo_save(cairo_);
	cairo_rectangle(cairo_, x, y, width, height);
	cairo_clip(cairo_);
}

void Painter::restore_state() { cairo_restore(cairo_); }

} // namespace mangosu::render
