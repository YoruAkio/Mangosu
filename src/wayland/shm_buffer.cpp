#include "wayland/shm_buffer.h"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/mman.h>
#include <unistd.h>

namespace mangosu::wayland {
namespace {

int create_shm_file() {
	char name[] = "/tmp/mangosu-shm-XXXXXX";
	int fd = mkstemp(name);
	if (fd < 0)
		return -1;
	unlink(name);
	return fd;
}

} // namespace

ShmBuffer::ShmBuffer(wl_shm *shm, int width, int height)
	: width_(width), height_(height) {
	int stride = width * 4;
	size_ = static_cast<size_t>(stride) * height;

	int fd = create_shm_file();
	if (fd < 0) {
		std::fprintf(stderr, "mangosu: unable to create shm file: %s\n",
					 std::strerror(errno));
		return;
	}
	if (ftruncate(fd, static_cast<off_t>(size_)) < 0) {
		std::fprintf(stderr, "mangosu: unable to resize shm file: %s\n",
					 std::strerror(errno));
		close(fd);
		return;
	}

	data_ = mmap(nullptr, size_, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (data_ == MAP_FAILED) {
		std::fprintf(stderr, "mangosu: unable to map shm buffer: %s\n",
					 std::strerror(errno));
		data_ = nullptr;
		close(fd);
		return;
	}

	wl_shm_pool *pool = wl_shm_create_pool(shm, fd, static_cast<int>(size_));
	close(fd);
	if (!pool) {
		std::fprintf(stderr, "mangosu: unable to create shm pool\n");
		munmap(data_, size_);
		data_ = nullptr;
		return;
	}

	buffer_ = wl_shm_pool_create_buffer(pool, 0, width, height, stride,
										WL_SHM_FORMAT_ARGB8888);
	wl_shm_pool_destroy(pool);
	if (!buffer_) {
		std::fprintf(stderr, "mangosu: unable to create shm buffer\n");
		munmap(data_, size_);
		data_ = nullptr;
		return;
	}

	static const wl_buffer_listener listener = {
		.release = handle_release,
	};
	wl_buffer_add_listener(buffer_, &listener, this);

	surface_ = cairo_image_surface_create_for_data(
		static_cast<unsigned char *>(data_), CAIRO_FORMAT_ARGB32, width, height,
		stride);
	cairo_ = cairo_create(surface_);
	valid_ = true;
}

ShmBuffer::~ShmBuffer() {
	if (cairo_)
		cairo_destroy(cairo_);
	if (surface_)
		cairo_surface_destroy(surface_);
	if (buffer_)
		wl_buffer_destroy(buffer_);
	if (data_)
		munmap(data_, size_);
}

void ShmBuffer::handle_release(void *data, wl_buffer *) {
	static_cast<ShmBuffer *>(data)->busy_ = false;
}

} // namespace mangosu::wayland
