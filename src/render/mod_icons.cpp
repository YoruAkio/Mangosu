#include "render/mod_icons.h"
#include "render/assets.h"
#include <array>
#include <cctype>
#include <string>
#include <unordered_map>
#include <utility>

namespace mangosu::render {
namespace {

constexpr auto icon_files =
	std::to_array<std::pair<std::string_view, std::string_view>>({
		{"NF", "mod-no-fail.png"},
		{"EZ", "mod-easy.png"},
		{"TD", "mod-touch-device.png"},
		{"HD", "mod-hidden.png"},
		{"HR", "mod-hard-rock.png"},
		{"SD", "mod-sudden-death.png"},
		{"DT", "mod-double-time.png"},
		{"RX", "mod-relax.png"},
		{"HT", "mod-half-time.png"},
		{"NC", "mod-nightcore.png"},
		{"FL", "mod-flashlight.png"},
		{"AT", "mod-autoplay.png"},
		{"SO", "mod-spun-out.png"},
		{"AP", "mod-autopilot.png"},
		{"PF", "mod-perfect.png"},
		{"4K", "mod-four-keys.png"},
		{"5K", "mod-five-keys.png"},
		{"6K", "mod-six-keys.png"},
		{"7K", "mod-seven-keys.png"},
		{"8K", "mod-eight-keys.png"},
		{"FI", "mod-fade-in.png"},
		{"RD", "mod-random.png"},
		{"CN", "mod-cinema.png"},
		{"TP", "mod-target-practice.png"},
		{"TG", "mod-target-practice.png"},
		{"9K", "mod-nine-keys.png"},
		{"10K", "mod-ten-keys.png"},
		{"1K", "mod-one-key.png"},
		{"3K", "mod-three-keys.png"},
		{"2K", "mod-two-keys.png"},
		{"V2", "mod-score-v2.png"},
		{"SV2", "mod-score-v2.png"},
		{"MR", "mod-mirror.png"},
		{"DC", "mod-daycore.png"},
		{"BL", "mod-blinds.png"},
		{"ST", "mod-strict-tracking.png"},
		{"AC", "mod-accuracy-challenge.png"},
		{"DA", "mod-difficulty-adjust.png"},
		{"CL", "mod-classic.png"},
		{"AL", "mod-alternate.png"},
		{"SG", "mod-single-tap.png"},
		{"TR", "mod-transform.png"},
		{"WG", "mod-wiggle.png"},
		{"SI", "mod-spin-in.png"},
		{"GR", "mod-grow.png"},
		{"DF", "mod-deflate.png"},
		{"WU", "mod-wind-up.png"},
		{"WD", "mod-wind-down.png"},
		{"TC", "mod-traceable.png"},
		{"BR", "mod-barrel-roll.png"},
		{"AD", "mod-approach-different.png"},
		{"MU", "mod-muted.png"},
		{"NS", "mod-no-scope.png"},
		{"MG", "mod-magnetised.png"},
		{"RP", "mod-repel.png"},
		{"AS", "mod-adaptive-speed.png"},
		{"FR", "mod-freeze-frame.png"},
		{"BU", "mod-bubbles.png"},
		{"SY", "mod-synesthesia.png"},
		{"DP", "mod-depth.png"},
		{"HO", "mod-hold-off.png"},
		{"CS", "mod-constant-speed.png"},
		{"IN", "mod-invert.png"},
		{"DS", "mod-dual-stages.png"},
		{"CO", "mod-cover.png"},
		{"NR", "mod-no-release.png"},
		{"FF", "mod-floating-fruits.png"},
		{"SW", "mod-swap.png"},
		{"BM", "mod-bloom.png"},
		{"SR", "mod-simplified-rhythm.png"},
		{"MF", "mod-moving-fast.png"},
	});

std::string normalize(std::string_view acronym) {
	std::string name;
	name.reserve(acronym.size());
	for (unsigned char character : acronym) {
		if (std::isalnum(character))
			name.push_back(static_cast<char>(std::toupper(character)));
	}
	return name;
}

std::string_view file_for(std::string_view acronym) {
	for (const auto &[key, file] : icon_files) {
		if (key == acronym)
			return file;
	}
	return {};
}

} // namespace

cairo_surface_t *mod_icon(std::string_view acronym) {
	static std::unordered_map<std::string, cairo_surface_t *> cache;
	std::string key = normalize(acronym);
	if (key.empty())
		return nullptr;

	auto cached = cache.find(key);
	if (cached != cache.end())
		return cached->second;

	cairo_surface_t *surface = nullptr;
	std::string_view file = file_for(key);
	auto directory = find_asset_directory("mods");
	if (!file.empty() && directory) {
		std::string path = *directory + "/" + std::string(file);
		surface = cairo_image_surface_create_from_png(path.c_str());
		if (cairo_surface_status(surface) != CAIRO_STATUS_SUCCESS) {
			cairo_surface_destroy(surface);
			surface = nullptr;
		}
	}

	cache.emplace(std::move(key), surface);
	return surface;
}

} // namespace mangosu::render
