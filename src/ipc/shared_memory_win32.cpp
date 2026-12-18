#ifdef _WIN32

#include "ipc/shared_memory.h"
#include <string>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace mangosu::ipc {
namespace {

std::wstring wide_name() { return std::wstring(L"Local\\mangosu_overlay"); }

} // namespace

SharedOverlayWriter::~SharedOverlayWriter() { close(); }

bool SharedOverlayWriter::open(std::size_t size, std::string &error) {
	close();
	if (size == 0) {
		error = "shared overlay size is zero";
		return false;
	}

	const std::wstring name = wide_name();
	HANDLE mapping =
		CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0,
						   static_cast<DWORD>(size), name.c_str());
	if (!mapping) {
		error = "unable to create shared overlay mapping";
		return false;
	}

	void *view = MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, size);
	if (!view) {
		CloseHandle(mapping);
		error = "unable to map shared overlay";
		return false;
	}

	mapping_ = mapping;
	view_ = view;
	size_ = size;
	return true;
}

void SharedOverlayWriter::close() {
	if (view_) {
		UnmapViewOfFile(view_);
		view_ = nullptr;
	}
	if (mapping_) {
		CloseHandle(static_cast<HANDLE>(mapping_));
		mapping_ = nullptr;
	}
	size_ = 0;
}

} // namespace mangosu::ipc

#endif
