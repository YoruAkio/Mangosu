#ifndef MANGOSU_IPC_SHARED_MEMORY_READER_H
#define MANGOSU_IPC_SHARED_MEMORY_READER_H

#ifdef _WIN32

#include "ipc/shared_overlay.h"
#include <cstddef>
#include <string>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace mangosu::ipc {

class SharedOverlayReader {
  public:
	SharedOverlayReader() = default;
	~SharedOverlayReader() { close(); }
	SharedOverlayReader(const SharedOverlayReader &) = delete;
	SharedOverlayReader &operator=(const SharedOverlayReader &) = delete;

	bool open(std::string &error) {
		close();
		mapping_ =
			OpenFileMappingW(FILE_MAP_READ, FALSE, L"Local\\mangosu_overlay");
		if (!mapping_) {
			error = "shared overlay mapping not found";
			return false;
		}
		view_ = MapViewOfFile(mapping_, FILE_MAP_READ, 0, 0,
							  shared_overlay_total_size());
		if (!view_) {
			CloseHandle(static_cast<HANDLE>(mapping_));
			mapping_ = nullptr;
			error = "unable to map shared overlay";
			return false;
		}
		size_ = shared_overlay_total_size();
		return true;
	}

	void close() {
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

	bool active() const { return view_ != nullptr; }
	const ShmOverlayHeader *header() const {
		if (!view_ || size_ < sizeof(ShmOverlayHeader))
			return nullptr;
		const auto *header = static_cast<const ShmOverlayHeader *>(view_);
		if (header->magic != kSharedOverlayMagic ||
			header->version != kSharedOverlayVersion)
			return nullptr;
		if (header->panel_count > kMaxPanels)
			return nullptr;
		return header;
	}

	const std::uint8_t *panel_pixels(const ShmPanelHeader &panel) const {
		if (!view_)
			return nullptr;
		const std::size_t offset = panel.data_offset;
		const std::size_t size = panel.data_size;
		if (offset + size > size_)
			return nullptr;
		return static_cast<const std::uint8_t *>(view_) + offset;
	}

  private:
	void *mapping_ = nullptr;
	void *view_ = nullptr;
	std::size_t size_ = 0;
};

} // namespace mangosu::ipc

#endif
#endif
