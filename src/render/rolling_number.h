#ifndef MANGOSU_RENDER_ROLLING_NUMBER_H
#define MANGOSU_RENDER_ROLLING_NUMBER_H

#include "render/theme.h"
#include <array>
#include <vector>

namespace mangosu::render {

class Painter;

struct NumberMetrics {
	double cell_width = 0.0;
	double ascent = 0.0;
	double line_height = 0.0;
	std::array<double, 10> advance{};
};

NumberMetrics measure_number(Painter &painter, const TextStyle &style);

// odometer style number that rolls its digits up when the value grows and
// down when it shrinks; retargeting mid roll keeps moving from the current
// position so frequent updates stay smooth
class RollingNumber {
  public:
	void reset(int value);
	void set(int value, double now);
	bool update(double now);
	bool animating() const { return animating_; }
	int value() const { return value_; }
	int digits() const;

	void draw(Painter &painter, const TextStyle &style,
			  const NumberMetrics &metrics, double right,
			  double baseline) const;

  private:
	struct Digit {
		double position = 0.0;
		double from = 0.0;
		double to = 0.0;
		double start = 0.0;
		bool active = false;
	};

	struct Sweep {
		bool active = false;
		int from = 0;
		int to = 0;
		double start = 0.0;
	};

	void start(Digit &digit, double target, double now);
	void set_static(int value);
	static int digit_count(int value);
	static int digit_at(int value, int place);
	static int wrap_digit(double position);

	std::vector<Digit> digits_;
	Sweep sweep_;
	int value_ = 0;
	bool initialized_ = false;
	bool animating_ = false;
};

} // namespace mangosu::render

#endif
