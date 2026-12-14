#include "util/format.h"
#include <format>

namespace mangosu {

std::string format_integer(double value) {
	if (value < 0.0)
		value = 0.0;
	return std::format("{:.0f}", value);
}

std::string format_decimal(double value) {
	if (value < 0.0)
		value = 0.0;
	return std::format("{:.2f}", value);
}

} // namespace mangosu
