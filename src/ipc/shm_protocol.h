#ifndef MANGOSU_IPC_SHM_PROTOCOL_H
#define MANGOSU_IPC_SHM_PROTOCOL_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MANGOSU_SHM_NAME "/mangosu_overlay"
#define MANGOSU_SHM_MAGIC 0x4D475355u /* "MGSU" */
#define MANGOSU_SHM_VERSION 1u
#define MANGOSU_MAX_PANELS 8u
#define MANGOSU_SLOT_COUNT 2u
#define MANGOSU_PANEL_MAX_WIDTH 1024u
#define MANGOSU_PANEL_MAX_HEIGHT 512u
#define MANGOSU_PANEL_MAX_STRIDE (MANGOSU_PANEL_MAX_WIDTH * 4u)
#define MANGOSU_PANEL_MAX_BYTES                                                \
	(MANGOSU_PANEL_MAX_STRIDE * MANGOSU_PANEL_MAX_HEIGHT)

/*
 * layout notes:
 * - fixed-width types only; natural alignment is identical on i386/x86_64
 * - keep fields ordered to avoid implicit padding
 */
typedef struct ShmPanelHeader {
	uint32_t visible;
	uint32_t width;
	uint32_t height;
	uint32_t stride;  /* bytes */
	int32_t offset_x; /* position relative to game window */
	int32_t offset_y;
	uint32_t data_offset; /* byte offset from start of SHM region */
	uint32_t data_size;	  /* bytes */
} ShmPanelHeader;

typedef struct ShmOverlayHeader {
	uint32_t magic;
	uint32_t version;
	uint32_t active_slot; /* 0 or 1 */
	uint32_t panel_count;
	uint64_t sequence;	   /* incremented after pixel data is published */
	uint32_t screen_width; /* coordinate space used by daemon layout */
	uint32_t screen_height;
	ShmPanelHeader panels[MANGOSU_MAX_PANELS];
} ShmOverlayHeader;

#define MANGOSU_SHM_DATA_OFFSET                                                \
	((uint32_t)((sizeof(ShmOverlayHeader) + 63u) & ~(uint32_t)63u))
#define MANGOSU_SHM_SLOT_STRIDE (MANGOSU_MAX_PANELS * MANGOSU_PANEL_MAX_BYTES)
#define MANGOSU_SHM_SIZE                                                       \
	(MANGOSU_SHM_DATA_OFFSET + MANGOSU_SLOT_COUNT * MANGOSU_SHM_SLOT_STRIDE)

static inline uint32_t mangosu_shm_panel_offset(uint32_t slot,
												uint32_t panel_index) {
	return MANGOSU_SHM_DATA_OFFSET + slot * MANGOSU_SHM_SLOT_STRIDE +
		   panel_index * MANGOSU_PANEL_MAX_BYTES;
}

#ifdef __cplusplus
}
#endif

#endif
