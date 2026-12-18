#ifndef MANGOSU_IPC_SHARED_MEMORY_H
#define MANGOSU_IPC_SHARED_MEMORY_H

#include "ipc/shared_overlay.h"
#include <cstddef>
#include <string>

namespace mangosu::ipc {

class SharedOverlayWriter {
  public:
	SharedOverlayWriter() = default;
	~SharedOverlayWriter();
	SharedOverlayWriter(const SharedOverlayWriter &) = delete;
	SharedOverlayWriter &operator=(const SharedOverlayWriter &) = delete;

	bool open(std::size_t size, std::string &error);
	void close();
	bool active() const { return view_ != nullptr; }
	std::size_t size() const { return size_; }
	void *data() const { return view_; }

  private:
	void *mapping_ = nullptr;
	void *view_ = nullptr;
	std::size_t size_ = 0;
};

} // namespace mangosu::ipc

#endif
