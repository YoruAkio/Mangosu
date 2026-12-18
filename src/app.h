#ifndef MANGOSU_APP_H
#define MANGOSU_APP_H

#include "config.h"
#include "overlay/mods_panel.h"
#include "overlay/now_playing_panel.h"
#include "overlay/stats_panel.h"
#include "platform/display.h"
#include "render/theme.h"
#include "tosu/client.h"
#include <memory>
#include <string>

namespace mangosu::ipc {
class ShmWriter;
}
namespace mangosu::shm {
class Display;
}

namespace mangosu {

class Application {
  public:
	Application(Config config, CliOverrides overrides, std::string config_path);
	~Application();

	int run();

  private:
	bool initialize();
	void event_loop();
	void apply_state(const GameState &state);
	void render_panels();
	void check_config_reload();
	bool rebuild_panels();
	bool create_display(std::string &error);
	void publish_shm();

	Config config_;
	CliOverrides overrides_;
	std::string config_path_;
	ConfigStamp config_stamp_;
	Theme theme_;
	std::unique_ptr<platform::Display> display_;
	std::unique_ptr<NowPlayingPanel> now_playing_;
	std::unique_ptr<StatsPanel> stats_;
	std::unique_ptr<ModsPanel> mods_;
	std::unique_ptr<tosu::Client> tosu_;
	std::unique_ptr<ipc::ShmWriter> shm_writer_;
	shm::Display *shm_display_ = nullptr;
	GameState state_;
	bool has_state_ = false;
};

} // namespace mangosu

#endif
