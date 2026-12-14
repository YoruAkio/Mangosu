#ifndef MANGOSU_TOSU_GAME_STATE_H
#define MANGOSU_TOSU_GAME_STATE_H

#include <string>
#include <vector>

namespace mangosu {

struct Hits {
	int great = 0;
	int ok = 0;
	int meh = 0;
	int miss = 0;
	int slider_break = 0;
	bool operator==(const Hits &) const = default;
};

struct GameState {
	bool has_beatmap = false;
	bool in_game = false;
	bool in_song_select = false;
	bool in_menu = false;
	bool in_result = false;
	std::string artist;
	std::string title;
	std::string mapper;
	std::string version;
	std::vector<std::string> mods;
	int length_ms = 0;
	Hits hits;
	double stars = 0.0;
	double pp = 0.0;
	double pp_fc = 0.0;
	// 100% performance for the beatmap currently selected in the menus;
	// tosu's play.pp.fc only refreshes after a play, so it goes stale when
	// the selection changes in song select
	double pp_fc_selected = 0.0;
	double progress = 0.0;
	bool operator==(const GameState &) const = default;
};

} // namespace mangosu

#endif
