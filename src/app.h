#ifndef MANGOSU_APP_H
#define MANGOSU_APP_H

#include "config.h"
#include "overlay/now_playing_panel.h"
#include "overlay/stats_panel.h"
#include "render/theme.h"
#include "tosu/client.h"
#include "wayland/display.h"
#include <memory>

namespace mangosu {

class Application {
  public:
	explicit Application(Config config);
	~Application();

	int run();

  private:
	bool initialize();
	void event_loop();
	void apply_state(const GameState &state);
	void render_panels();

	Config config_;
	Theme theme_;
	wayland::Display display_;
	std::unique_ptr<NowPlayingPanel> now_playing_;
	std::unique_ptr<StatsPanel> stats_;
	tosu::Client tosu_;
	GameState state_;
	bool has_state_ = false;
};

} // namespace mangosu

#endif
