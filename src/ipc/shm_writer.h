#ifndef MANGOSU_IPC_SHM_WRITER_H
#define MANGOSU_IPC_SHM_WRITER_H

#include "ipc/shm_protocol.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace mangosu::ipc {

struct PanelPixels {
	bool visible = false;
	int32_t x = 0;
	int32_t y = 0;
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t stride = 0;
	const unsigned char *data = nullptr;
};

class ShmWriter {
  public:
	ShmWriter() = default;
	~ShmWriter();
	ShmWriter(const ShmWriter &) = delete;
	ShmWriter &operator=(const ShmWriter &) = delete;

	bool open(std::string &error);
	void close();
	bool publish(const std::vector<PanelPixels> &panels, uint32_t screen_width,
				 uint32_t screen_height);
	void clear();

  private:
	int fd_ = -1;
	void *mapping_ = nullptr;
	size_t size_ = 0;
	ShmOverlayHeader *header_ = nullptr;
	uint64_t sequence_ = 0;
	bool owner_ = false;
};

} // namespace mangosu::ipc

#endif
