#include "tosu/payload.h"
#include <algorithm>
#include <cctype>
#include <nlohmann/json.hpp>

namespace mangosu::tosu {
namespace {

const nlohmann::json *field(const nlohmann::json &object, const char *key) {
	if (!object.is_object())
		return nullptr;
	auto it = object.find(key);
	if (it == object.end() || it->is_null())
		return nullptr;
	return &*it;
}

const nlohmann::json &object_field(const nlohmann::json &object,
								   const char *key) {
	static const nlohmann::json empty = nlohmann::json::object();
	const nlohmann::json *value = field(object, key);
	if (!value || !value->is_object())
		return empty;
	return *value;
}

std::string string_field(const nlohmann::json &object, const char *key) {
	const nlohmann::json *value = field(object, key);
	if (!value || !value->is_string())
		return {};
	return value->get<std::string>();
}

double number_field(const nlohmann::json &object, const char *key) {
	const nlohmann::json *value = field(object, key);
	if (!value || !value->is_number())
		return 0.0;
	return value->get<double>();
}

std::string preferred_string(const nlohmann::json &object,
							 const char *unicode_key, const char *plain_key) {
	std::string value = string_field(object, unicode_key);
	if (!value.empty())
		return value;
	return string_field(object, plain_key);
}

} // namespace

std::optional<GameState> parse_payload(std::string_view text) {
	nlohmann::json document =
		nlohmann::json::parse(text.begin(), text.end(), nullptr, false);
	if (document.is_discarded() || !document.is_object())
		return std::nullopt;

	const auto &beatmap = object_field(document, "beatmap");
	const auto &play = object_field(document, "play");
	const auto &state_info = object_field(document, "state");

	GameState state;
	state.artist = preferred_string(beatmap, "artistUnicode", "artist");
	state.title = preferred_string(beatmap, "titleUnicode", "title");
	state.mapper = string_field(beatmap, "mapper");
	state.version = string_field(beatmap, "version");
	state.has_beatmap = !state.title.empty();

	// tosu reports gameplay as state 2 and song select as state 5; match the
	// names too because older versions capitalise them differently
	std::string state_name = string_field(state_info, "name");
	std::transform(state_name.begin(), state_name.end(), state_name.begin(),
				   [](unsigned char character) {
					   return static_cast<char>(std::tolower(character));
				   });
	int state_number = -1;
	if (const nlohmann::json *number = field(state_info, "number")) {
		if (number->is_number())
			state_number = static_cast<int>(number->get<double>());
	}
	state.in_game = state_name == "play" || state_number == 2;
	state.in_song_select =
		state_name == "selectplay" || state_name == "selectmulti" ||
		state_name == "songselect" || state_name == "song_select" ||
		state_number == 5 || state_number == 13;
	state.in_menu =
		state_name == "menu" || state_name == "mainmenu" || state_number == 0;
	state.in_result = state_name == "resultscreen" || state_name == "result" ||
					  state_name == "results" || state_number == 7;

	const auto &time = object_field(beatmap, "time");
	state.length_ms = static_cast<int>(number_field(time, "mp3Length"));
	if (state.length_ms <= 0)
		state.length_ms = static_cast<int>(number_field(time, "lastObject"));

	const auto &stars = object_field(object_field(beatmap, "stats"), "stars");
	state.stars = number_field(stars, "total");
	if (state.length_ms > 0) {
		double live = number_field(time, "live");
		state.progress =
			std::clamp(live / static_cast<double>(state.length_ms), 0.0, 1.0);
	}

	const auto &hits = object_field(play, "hits");
	state.hits.great = static_cast<int>(number_field(hits, "300"));
	state.hits.ok = static_cast<int>(number_field(hits, "100"));
	state.hits.meh = static_cast<int>(number_field(hits, "50"));
	state.hits.miss = static_cast<int>(number_field(hits, "0"));
	state.hits.slider_break =
		static_cast<int>(number_field(hits, "sliderBreaks"));

	const auto &pp = object_field(play, "pp");
	state.pp = number_field(pp, "current");
	state.pp_fc = number_field(pp, "fc");

	return state;
}

} // namespace mangosu::tosu
