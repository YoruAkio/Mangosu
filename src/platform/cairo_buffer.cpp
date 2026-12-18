#include "platform/cairo_buffer.h"
#include <algorithm>

namespace mangosu::platform {

CairoBuffer::CairoBuffer(int width, int height)
	: width_(std::max(width, 1)), height_(std::max(height, 1)),
	  stride_(cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, width_)) {
	if (stride_ <= 0)
		return;
	size_ = static_cast<size_t>(stride_) * static_cast<size_t>(height_);
	data_ = static_cast<unsigned char *>(::operator new(size_, std::nothrow));
	if (!data_)
		return;
	surface_ = cairo_image_surface_create_for_data(data_, CAIRO_FORMAT_ARGB32,
												   width_, height_, stride_);
	if (cairo_surface_status(surface_) != CAIRO_STATUS_SUCCESS)
		return;
	cairo_ = cairo_create(surface_);
	if (cairo_status(cairo_) != CAIRO_STATUS_SUCCESS)
		return;
	valid_ = true;
}

CairoBuffer::~CairoBuffer() {
	if (cairo_)
		cairo_destroy(cairo_);
	if (surface_)
		cairo_surface_destroy(surface_);
	::operator delete(data_);
}

} // namespace mangosu::platform
