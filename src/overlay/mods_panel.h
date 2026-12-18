#ifndef MANGOSU_OVERLAY_MODS_PANEL_H
#define MANGOSU_OVERLAY_MODS_PANEL_H

#include "overlay/panel.h"
#include "render/theme.h"
#include "tosu/game_state.h"
#include <string>
#include <vector>

namespace mangosu {

class ModsPanel : public Panel {
  public:
	ModsPanel(platform::Display &display, const Theme &theme,
			  const Panel &anchor, int margin);
	void set_state(const GameState &state);
	bool animating() const;

  protected:
	Size measure(render::Painter &painter) override;
	void paint(render::Painter &painter, uint32_t width,
			   uint32_t height) override;
	void position(uint32_t width, uint32_t height, int &left,
				  int &top) const override;

  private:
	struct Icon {
		std::string acronym;
		double start = 0.0;
		double from_distance = 0.0;
		double to_distance = 0.0;
		bool animate = false;
	};

	double pill_width(size_t count) const;
	double pill_height() const;
	double icon_distance(size_t count, size_t index) const;
	double transition(double now) const;
	double animated_width(double now) const;

	const Theme &theme_;
	const Panel &anchor_;
	std::vector<Icon> icons_;
	std::vector<std::string> mods_;
	double width_from_ = 0.0;
	double width_to_ = 0.0;
	double width_start_ = 0.0;
};

} // namespace mangosu

#endif
