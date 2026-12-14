#include "render/assets.h"
#include <climits>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <unistd.h>
#include <vector>

namespace mangosu::render {
namespace {

std::string executable_dir() {
	char path[PATH_MAX];
	ssize_t length = readlink("/proc/self/exe", path, sizeof(path) - 1);
	if (length <= 0)
		return {};
	path[length] = '\0';

	std::string result(path);
	size_t slash = result.rfind('/');
	if (slash == std::string::npos)
		return {};
	return result.substr(0, slash);
}

std::optional<std::string> existing_directory(std::filesystem::path candidate) {
	std::error_code code;
	if (std::filesystem::is_directory(candidate, code))
		return candidate.string();
	return std::nullopt;
}

} // namespace

std::optional<std::string> find_asset_directory(std::string_view name) {
	std::vector<std::filesystem::path> roots;
	if (const char *configured = std::getenv("MANGOSU_ASSET_DIR");
		configured && *configured)
		roots.emplace_back(configured);

	roots.emplace_back("assets");

	std::string executable = executable_dir();
	if (!executable.empty()) {
		roots.emplace_back(std::filesystem::path(executable) / "assets");
		roots.emplace_back(std::filesystem::path(executable) / ".." / "assets");
		roots.emplace_back(std::filesystem::path(executable) / ".." / "share" /
						   "mangosu" / "assets");
	}

#ifdef MANGOSU_ASSETS_DIR
	roots.emplace_back(MANGOSU_ASSETS_DIR);
#endif

	for (const std::filesystem::path &root : roots) {
		auto directory = existing_directory(root / name);
		if (directory)
			return directory;
	}
	return std::nullopt;
}

} // namespace mangosu::render
