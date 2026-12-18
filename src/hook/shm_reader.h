#ifndef MANGOSU_HOOK_SHM_READER_H
#define MANGOSU_HOOK_SHM_READER_H

#include "../ipc/shm_protocol.h"
#include <fcntl.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#if defined(__GNUC__) || defined(__clang__)
#define MANGOSU_ACQUIRE_FENCE() __atomic_thread_fence(__ATOMIC_ACQUIRE)
#else
#define MANGOSU_ACQUIRE_FENCE() ((void)0)
#endif

typedef struct MangosuShmReader {
	int fd;
	size_t size;
	void *mapping;
	const ShmOverlayHeader *header;
} MangosuShmReader;

static inline void mangosu_shm_reader_init(MangosuShmReader *reader) {
	reader->fd = -1;
	reader->size = 0;
	reader->mapping = NULL;
	reader->header = NULL;
}

static inline void mangosu_shm_reader_close(MangosuShmReader *reader) {
	if (reader->mapping && reader->mapping != MAP_FAILED)
		munmap(reader->mapping, reader->size);
	if (reader->fd >= 0)
		close(reader->fd);
	mangosu_shm_reader_init(reader);
}

static inline int mangosu_shm_reader_ensure(MangosuShmReader *reader) {
	if (reader->mapping && reader->header)
		return 1;
	if (reader->fd < 0) {
		reader->fd = shm_open(MANGOSU_SHM_NAME, O_RDONLY, 0);
		if (reader->fd < 0)
			return 0;
	}
	struct stat st;
	if (fstat(reader->fd, &st) != 0 ||
		(size_t)st.st_size < MANGOSU_SHM_DATA_OFFSET) {
		mangosu_shm_reader_close(reader);
		return 0;
	}
	reader->size = (size_t)st.st_size;
	reader->mapping =
		mmap(NULL, reader->size, PROT_READ, MAP_SHARED, reader->fd, 0);
	if (reader->mapping == MAP_FAILED) {
		reader->mapping = NULL;
		mangosu_shm_reader_close(reader);
		return 0;
	}
	reader->header = (const ShmOverlayHeader *)reader->mapping;
	if (reader->header->magic != MANGOSU_SHM_MAGIC ||
		reader->header->version != MANGOSU_SHM_VERSION) {
		mangosu_shm_reader_close(reader);
		return 0;
	}
	return 1;
}

#endif
