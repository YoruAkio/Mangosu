#include "render/rolling_number.h"
#include "render/painter.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

namespace mangosu::render {
namespace {

constexpr double roll_duration = 0.38;

double smoothstep(double edge0, double edge1, double value) {
	double t = std::clamp((value - edge0) / (edge1 - edge0), 0.0, 1.0);
	return t * t * (3.0 - 2.0 * t);
}

void draw_digit(Painter &painter, const TextStyle &style,
				const NumberMetrics &metrics, int digit, double left,
				double top, double offset, const Color &color) {
	double fade = 1.0 - smoothstep(0.2, 0.75, std::abs(offset));
	if (fade <= 0.01)
		return;

	Color faded = color;
	faded.a *= fade;

	static constexpr std::string_view digits = "0123456789";
	double x = left + (metrics.cell_width - metrics.advance[digit]) / 2.0;
	double y = top + offset * metrics.line_height;
	painter.draw_text(digits.substr(digit, 1), style, faded, x, y);
}

} // namespace

NumberMetrics measure_number(Painter &painter, const TextStyle &style) {
	NumberMetrics metrics;
	static constexpr std::string_view digits = "0123456789";
	for (size_t i = 0; i < digits.size(); i++) {
		metrics.advance[i] = painter.text_width(digits.substr(i, 1), style);
		metrics.cell_width = std::max(metrics.cell_width, metrics.advance[i]);
	}
	metrics.ascent = painter.ascent(style);
	metrics.line_height = painter.line_height(style);
	return metrics;
}

void RollingNumber::reset(int value) {
	value = std::max(value, 0);
	value_ = value;
	int count = digit_count(value);
	digits_.assign(count, Digit{});
	for (int place = 0; place < count; place++) {
		digits_[place].position = digit_at(value, place);
		digits_[place].to = digits_[place].position;
	}
	initialized_ = true;
	animating_ = false;
}

int RollingNumber::digits() const {
	return std::max(static_cast<int>(digits_.size()), 1);
}

void RollingNumber::start(Digit &digit, double target, double now) {
	digit.from = digit.position;
	digit.to = target;
	digit.start = now;
	digit.active = true;
	animating_ = true;
}

void RollingNumber::set(int value, double now) {
	value = std::max(value, 0);
	if (!initialized_) {
		reset(value);
		return;
	}
	if (value == value_)
		return;

	update(now);

	int count = digit_count(value);
	int current = static_cast<int>(digits_.size());
	if (value < value_ && count < current) {
		// shrinking the digit count would leave a fake leading zero on
		// screen, so reset those jumps instead of rolling them
		reset(value);
		return;
	}

	bool increasing = value > value_;
	value_ = value;

	if (count > current) {
		digits_.resize(count);
		for (int place = current; place < count; place++) {
			Digit &digit = digits_[place];
			int target = digit_at(value, place);
			digit.position = 0.0;
			start(digit, target, now);
		}
	}

	for (int place = 0; place < count; place++) {
		Digit &digit = digits_[place];
		int target = digit_at(value, place);
		if (!digit.active && wrap_digit(digit.position) == target)
			continue;
		if (digit.active && wrap_digit(digit.to) == target)
			continue;

		double destination = target;
		if (increasing) {
			while (destination <= digit.position + 1e-6)
				destination += 10.0;
		} else {
			while (destination >= digit.position - 1e-6)
				destination -= 10.0;
		}
		start(digit, destination, now);
	}
}

bool RollingNumber::update(double now) {
	bool animating = false;
	for (Digit &digit : digits_) {
		if (!digit.active)
			continue;

		double progress = (now - digit.start) / roll_duration;
		if (progress >= 1.0) {
			digit.position = std::fmod(digit.to, 10.0);
			if (digit.position < 0.0)
				digit.position += 10.0;
			digit.to = digit.position;
			digit.active = false;
			continue;
		}

		if (progress > 0.0) {
			double eased = 1.0 - std::pow(1.0 - progress, 3.0);
			digit.position = digit.from + (digit.to - digit.from) * eased;
		}
		animating = true;
	}

	animating_ = animating;
	return animating_;
}

void RollingNumber::draw(Painter &painter, const TextStyle &style,
						 const NumberMetrics &metrics, double right,
						 double baseline) const {
	double top = baseline - metrics.ascent;
	int count = static_cast<int>(digits_.size());
	if (!animating_) {
		std::string text;
		text.reserve(count);
		for (int place = count - 1; place >= 0; place--)
			text.push_back(
				static_cast<char>('0' + wrap_digit(digits_[place].position)));
		painter.draw_text(text, style, right - count * metrics.cell_width, top);
		return;
	}

	for (int place = 0; place < count; place++) {
		double left = right - (place + 1) * metrics.cell_width;
		double position = digits_[place].position;
		double base = std::floor(position);
		double fraction = position - base;

		painter.clip_rect(left, top, metrics.cell_width, metrics.line_height);
		draw_digit(painter, style, metrics, wrap_digit(base), left, top,
				   -fraction, style.color);
		if (fraction > 0.001) {
			draw_digit(painter, style, metrics, wrap_digit(base + 1.0), left,
					   top, 1.0 - fraction, style.color);
		}
		painter.restore_state();
	}
}

int RollingNumber::digit_count(int value) {
	int count = 1;
	while (value >= 10) {
		value /= 10;
		count++;
	}
	return count;
}

int RollingNumber::digit_at(int value, int place) {
	while (place-- > 0)
		value /= 10;
	return value % 10;
}

int RollingNumber::wrap_digit(double position) {
	int digit = static_cast<int>(std::floor(position)) % 10;
	if (digit < 0)
		digit += 10;
	return digit;
}

} // namespace mangosu::render
