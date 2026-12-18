#include "render/assets.h"
#include <climits>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <unistd.h>
#endif

namespace mangosu::render {
namespace {

std::string executable_dir() {
#ifdef _WIN32
	wchar_t path[MAX_PATH];
	DWORD length = GetModuleFileNameW(nullptr, path, MAX_PATH);
	if (length == 0 || length >= MAX_PATH)
		return {};
	return std::filesystem::path(path).parent_path().string();
#else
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
#endif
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
