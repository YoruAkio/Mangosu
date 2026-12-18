#include "ipc/shm_writer.h"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>

#ifndef _WIN32
#include <cerrno>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace mangosu::ipc {
namespace {

constexpr uint32_t kAlignment = 64;

uint32_t clamp_u32(uint32_t value, uint32_t max_value) {
	return std::min(value, max_value);
}

} // namespace

ShmWriter::~ShmWriter() { close(); }

bool ShmWriter::open(std::string &error) {
	close();

#ifdef _WIN32
	error = "hook mode shared memory publisher is not supported on Windows (use backend=win32_hook)";
	return false;
#else
	fd_ = ::shm_open(MANGOSU_SHM_NAME, O_CREAT | O_RDWR, 0666);
	if (fd_ < 0) {
		error = std::string("unable to open shared memory ") +
				MANGOSU_SHM_NAME + ": " + std::strerror(errno);
		return false;
	}
	owner_ = true;

	size_ = MANGOSU_SHM_SIZE;
	if (::ftruncate(fd_, static_cast<off_t>(size_)) != 0) {
		error = std::string("unable to size shared memory: ") +
				std::strerror(errno);
		close();
		return false;
	}

	mapping_ =
		::mmap(nullptr, size_, PROT_READ | PROT_WRITE, MAP_SHARED, fd_, 0);
	if (mapping_ == MAP_FAILED) {
		mapping_ = nullptr;
		error =
			std::string("unable to map shared memory: ") + std::strerror(errno);
		close();
		return false;
	}

	header_ = static_cast<ShmOverlayHeader *>(mapping_);
	std::memset(header_, 0, sizeof(*header_));
	header_->magic = MANGOSU_SHM_MAGIC;
	header_->version = MANGOSU_SHM_VERSION;
	header_->active_slot = 0;
	header_->panel_count = 0;
	header_->sequence = 0;
	header_->screen_width = 0;
	header_->screen_height = 0;
	sequence_ = 0;
	return true;
#endif
}

void ShmWriter::close() {
	if (header_) {
		// mark unpublished/empty so hook can stop drawing stale content
		header_->panel_count = 0;
		header_->sequence = sequence_ + 1;
		std::atomic_thread_fence(std::memory_order_release);
	}
#ifndef _WIN32
	if (mapping_) {
		::munmap(mapping_, size_);
		mapping_ = nullptr;
	}
	if (fd_ >= 0) {
		::close(fd_);
		fd_ = -1;
	}
	if (owner_) {
		::shm_unlink(MANGOSU_SHM_NAME);
		owner_ = false;
	}
#else
	mapping_ = nullptr;
	fd_ = -1;
	owner_ = false;
#endif
	header_ = nullptr;
	size_ = 0;
}

bool ShmWriter::publish(const std::vector<PanelPixels> &panels,
						uint32_t screen_width, uint32_t screen_height) {
	if (!header_)
		return false;

	const uint32_t active = header_->active_slot % MANGOSU_SLOT_COUNT;
	const uint32_t write_slot = (active + 1u) % MANGOSU_SLOT_COUNT;
	const uint32_t count =
		clamp_u32(static_cast<uint32_t>(panels.size()), MANGOSU_MAX_PANELS);

	for (uint32_t index = 0; index < MANGOSU_MAX_PANELS; ++index) {
		ShmPanelHeader &slot = header_->panels[index];
		std::memset(&slot, 0, sizeof(slot));
		if (index >= count)
			continue;

		const PanelPixels &panel = panels[index];
		slot.visible = panel.visible ? 1u : 0u;
		slot.offset_x = panel.x;
		slot.offset_y = panel.y;
		slot.width = clamp_u32(panel.width, MANGOSU_PANEL_MAX_WIDTH);
		slot.height = clamp_u32(panel.height, MANGOSU_PANEL_MAX_HEIGHT);
		slot.stride = slot.width * 4u;
		slot.data_offset = mangosu_shm_panel_offset(write_slot, index);
		slot.data_size = slot.stride * slot.height;

		if (!panel.visible || !panel.data || slot.width == 0 ||
			slot.height == 0 || slot.data_offset + slot.data_size > size_)
			continue;

		auto *destination =
			static_cast<unsigned char *>(mapping_) + slot.data_offset;
		const uint32_t copy_width = std::min(slot.width, panel.width);
		const uint32_t copy_height = std::min(slot.height, panel.height);
		const uint32_t source_stride =
			panel.stride ? panel.stride : copy_width * 4u;
		for (uint32_t row = 0; row < copy_height; ++row) {
			const unsigned char *source =
				panel.data + static_cast<size_t>(row) * source_stride;
			unsigned char *dest =
				destination + static_cast<size_t>(row) * slot.stride;
			std::memcpy(dest, source, static_cast<size_t>(copy_width) * 4u);
		}
	}

	header_->panel_count = count;
	header_->screen_width = screen_width;
	header_->screen_height = screen_height;
	std::atomic_thread_fence(std::memory_order_release);
	header_->active_slot = write_slot;
	++sequence_;
	header_->sequence = sequence_;
	std::atomic_thread_fence(std::memory_order_release);
	return true;
}

void ShmWriter::clear() {
	if (!header_)
		return;
	header_->panel_count = 0;
	header_->screen_width = 0;
	header_->screen_height = 0;
	++sequence_;
	header_->sequence = sequence_;
	std::atomic_thread_fence(std::memory_order_release);
}

} // namespace mangosu::ipc
