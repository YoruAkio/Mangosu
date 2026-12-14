#include "tosu/payload.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <nlohmann/json.hpp>
#include <string_view>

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

std::string uppercase(std::string_view value) {
	std::string result;
	result.reserve(value.size());
	for (unsigned char character : value) {
		if (std::isalnum(character))
			result.push_back(static_cast<char>(std::toupper(character)));
	}
	return result;
}

constexpr auto stable_mod_names = std::to_array<const char *>({
	"NF", "EZ", "TD", "HD",	 "HR", "SD", "DT", "RX", "HT", "NC", "FL",
	"AT", "SO", "AP", "PF",	 "4K", "5K", "6K", "7K", "8K", "FI", "RD",
	"CN", "TG", "9K", "10K", "1K", "3K", "2K", "V2", "MR",
});

// names to try when only the concatenated mod name is available, longest
// first so 10K and SV2 are matched before their shorter prefixes
constexpr auto known_mod_names = std::to_array<const char *>({
	"SV2", "10K", "AC", "AD", "AL", "AP", "AS", "AT", "BL", "BM", "BR", "BU",
	"CL",  "CN",  "CO", "CS", "DA", "DC", "DF", "DP", "DS", "DT", "EZ", "FF",
	"FI",  "FL",  "FR", "GR", "HD", "HO", "HR", "HT", "IN", "MF", "MG", "MR",
	"MU",  "NC",  "NF", "NR", "NS", "PF", "RD", "RP", "RX", "SD", "SG", "SI",
	"SO",  "SR",  "ST", "SW", "SY", "TC", "TD", "TG", "TP", "TR", "V2", "WD",
	"WG",  "WU",  "1K", "2K", "3K", "4K", "5K", "6K", "7K", "8K", "9K", "NM",
});

void add_mod(std::vector<std::string> &mods, std::string_view value) {
	std::string name = uppercase(value);
	if (name.empty())
		return;
	if (name == "TG")
		name = "TP";
	else if (name == "V2")
		name = "SV2";
	if (name == "NM")
		return;
	if (std::find(mods.begin(), mods.end(), name) != mods.end())
		return;
	mods.push_back(std::move(name));
}

std::vector<std::string> parse_number_mods(int64_t number) {
	std::vector<std::string> mods;
	for (size_t bit = 0; bit < stable_mod_names.size(); bit++) {
		if (number & (int64_t{1} << bit))
			add_mod(mods, stable_mod_names[bit]);
	}
	return mods;
}

std::vector<std::string> parse_name_mods(std::string_view name) {
	std::vector<std::string> mods;
	std::string remaining = uppercase(name);
	while (!remaining.empty()) {
		bool found = false;
		for (const char *candidate : known_mod_names) {
			std::string_view key(candidate);
			if (remaining.starts_with(key)) {
				add_mod(mods, key);
				remaining.erase(0, key.size());
				found = true;
				break;
			}
		}
		if (!found)
			break;
	}
	return mods;
}

std::vector<std::string> parse_mods_value(const nlohmann::json &value) {
	std::vector<std::string> mods;

	if (value.is_number()) {
		int64_t number = static_cast<int64_t>(value.get<double>());
		if (number < 0)
			number = 0;
		mods = parse_number_mods(number);
	} else if (value.is_string()) {
		mods = parse_name_mods(value.get<std::string>());
	} else if (value.is_object()) {
		if (const nlohmann::json *array = field(value, "array");
			array && array->is_array()) {
			for (const auto &element : *array) {
				if (element.is_string()) {
					add_mod(mods, element.get<std::string>());
				} else if (element.is_object()) {
					add_mod(mods, string_field(element, "acronym"));
				}
			}
		}

		if (mods.empty()) {
			if (const nlohmann::json *number = field(value, "number");
				number && number->is_number()) {
				int64_t raw = static_cast<int64_t>(number->get<double>());
				if (raw > 0)
					mods = parse_number_mods(raw);
			}
		}
		if (mods.empty())
			mods = parse_name_mods(string_field(value, "name"));
	}

	// nightcore and perfect already imply double time and sudden death
	if (std::find(mods.begin(), mods.end(), "NC") != mods.end())
		mods.erase(std::remove(mods.begin(), mods.end(), "DT"), mods.end());
	if (std::find(mods.begin(), mods.end(), "PF") != mods.end())
		mods.erase(std::remove(mods.begin(), mods.end(), "SD"), mods.end());
	return mods;
}

std::vector<std::string> parse_mods(const nlohmann::json &play,
									const nlohmann::json &results) {
	// tosu fills play.mods for every screen; an empty value means no mods, so
	// only fall back when the object is missing entirely
	if (const nlohmann::json *mods = field(play, "mods"))
		return parse_mods_value(*mods);
	if (const nlohmann::json *mods = field(results, "mods"))
		return parse_mods_value(*mods);
	return {};
}

} // namespace

std::optional<GameState> parse_payload(std::string_view text) {
	nlohmann::json document =
		nlohmann::json::parse(text.begin(), text.end(), nullptr, false);
	if (document.is_discarded() || !document.is_object())
		return std::nullopt;

	const auto &beatmap = object_field(document, "beatmap");
	const auto &play = object_field(document, "play");
	const auto &results = object_field(document, "resultsScreen");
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
	const auto &performance_accuracy =
		object_field(object_field(document, "performance"), "accuracy");
	state.pp_fc_selected = number_field(performance_accuracy, "100");
	state.mods = parse_mods(play, results);

	return state;
}

} // namespace mangosu::tosu
