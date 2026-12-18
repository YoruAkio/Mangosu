#include "gl_renderer.h"
#include "shm_reader.h"

#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef RTLD_NEXT
#define RTLD_NEXT ((void *)-1l)
#endif

#ifndef GLXDrawable
typedef void *GLXDrawable;
#endif
#ifndef GLXContext
typedef void *GLXContext;
#endif

typedef void (*GlXSwapBuffersProc)(void *dpy, GLXDrawable drawable);
typedef unsigned int (*EglBooleanProc)(void *dpy, void *surface);
typedef void *(*DlsymProc)(void *, const char *);
typedef void *(*GlXGetProcAddressProc)(const unsigned char *);

static GlXSwapBuffersProc real_glx_swap_buffers = nullptr;
static EglBooleanProc real_egl_swap_buffers = nullptr;
static DlsymProc real_dlsym = nullptr;
static GlXGetProcAddressProc real_glx_get_proc_address = nullptr;
static GlXGetProcAddressProc real_glx_get_proc_address_arb = nullptr;

static DlsymProc load_real_dlsym() {
	if (real_dlsym)
		return real_dlsym;

	const char *versions[] = {"GLIBC_2.34", "GLIBC_2.2.5", "GLIBC_2.0"};
	for (const char *version : versions) {
		void *fn = dlvsym(RTLD_NEXT, "dlsym", version);
		if (fn) {
			real_dlsym = (DlsymProc)fn;
			return real_dlsym;
		}
	}
	return nullptr;
}

static MangosuShmReader shm_reader;
static MangosuGlRenderer renderer;
static uint64_t last_sequence = 0;
static uint32_t last_panel_count = 0;
static uint64_t panel_seq[8];
static int hook_disabled = 0;
static int init_done = 0;

static int test_quad = 0;

static void hook_init() {
	if (init_done)
		return;
	init_done = 1;
	const char *disable = getenv("MANGOSU_HOOK_DISABLE");
	if (disable && *disable && strcmp(disable, "0") != 0) {
		hook_disabled = 1;
		return;
	}
	const char *test = getenv("MANGOSU_HOOK_TEST");
	test_quad = (test && *test && strcmp(test, "0") != 0);
	mangosu_shm_reader_init(&shm_reader);
	mangosu_gl_renderer_init(&renderer);
}

extern "C" void *mangosu_hook_lookup(const char *name) {
	DlsymProc dlsym_fn = load_real_dlsym();
	void *symbol = nullptr;
	if (real_glx_get_proc_address)
		symbol = real_glx_get_proc_address((const unsigned char *)name);
	if (!symbol && real_glx_get_proc_address_arb)
		symbol = real_glx_get_proc_address_arb((const unsigned char *)name);
	if (!symbol && dlsym_fn)
		symbol = dlsym_fn(RTLD_NEXT, name);
	if (!symbol && dlsym_fn)
		symbol = dlsym_fn(RTLD_DEFAULT, name);
	return symbol;
}

static void ensure_real_symbols() {
	if (!real_glx_swap_buffers)
		real_glx_swap_buffers =
			(GlXSwapBuffersProc)mangosu_hook_lookup("glXSwapBuffers");
	if (!real_egl_swap_buffers)
		real_egl_swap_buffers =
			(EglBooleanProc)mangosu_hook_lookup("eglSwapBuffers");
	if (!real_glx_get_proc_address)
		real_glx_get_proc_address =
			(GlXGetProcAddressProc)mangosu_hook_lookup("glXGetProcAddress");
	if (!real_glx_get_proc_address_arb)
		real_glx_get_proc_address_arb =
			(GlXGetProcAddressProc)mangosu_hook_lookup("glXGetProcAddressARB");
}

static void draw_overlay() {
	if (hook_disabled)
		return;
	hook_init();
	if (hook_disabled)
		return;
	if (test_quad) {
		static unsigned char pixel[4] = {0, 255, 128,
										 220}; /* BGRA premultiplied-ish test */
		mangosu_gl_renderer_draw(&renderer, 0, pixel, 1, 1, 4, 24, 24, 256, 256,
								 1);
		return;
	}
	if (!mangosu_shm_reader_ensure(&shm_reader))
		return;
	const ShmOverlayHeader *header = shm_reader.header;
	if (!header)
		return;
	if (header->magic != MANGOSU_SHM_MAGIC ||
		header->version != MANGOSU_SHM_VERSION)
		return;
	if (header->sequence == 0 || header->panel_count == 0)
		return;

	const uint64_t seq1 = header->sequence;
	MANGOSU_ACQUIRE_FENCE();
	const uint32_t slot = header->active_slot % MANGOSU_SLOT_COUNT;
	const uint32_t count = header->panel_count > MANGOSU_MAX_PANELS
							   ? MANGOSU_MAX_PANELS
							   : header->panel_count;
	const uint32_t screen_w =
		header->screen_width ? header->screen_width : 1920;
	const uint32_t screen_h =
		header->screen_height ? header->screen_height : 1080;
	if (screen_w == 0 || screen_h == 0)
		return;

	for (uint32_t i = 0; i < count; ++i) {
		const ShmPanelHeader panel = header->panels[i];
		if (!panel.visible || panel.width == 0 || panel.height == 0 ||
			panel.stride == 0)
			continue;
		uint32_t offset = panel.data_offset;
		if (offset == 0)
			offset = mangosu_shm_panel_offset(slot, i);
		if ((size_t)offset + (size_t)panel.data_size > shm_reader.size)
			continue;
		const unsigned char *data =
			(const unsigned char *)shm_reader.mapping + offset;
		int changed = (seq1 != last_sequence) || (panel_seq[i] != seq1) ||
					  (i >= last_panel_count);
		mangosu_gl_renderer_draw(&renderer, i, data, panel.width, panel.height,
								 panel.stride, panel.offset_x, panel.offset_y,
								 screen_w, screen_h, changed);
		panel_seq[i] = seq1;
	}

	MANGOSU_ACQUIRE_FENCE();
	const uint64_t seq2 = header->sequence;
	if (seq1 == seq2) {
		last_sequence = seq1;
		last_panel_count = count;
	}
}

extern "C" void glXSwapBuffers(void *dpy, GLXDrawable drawable) {
	ensure_real_symbols();
	draw_overlay();
	if (real_glx_swap_buffers)
		real_glx_swap_buffers(dpy, drawable);
}

extern "C" unsigned int eglSwapBuffers(void *dpy, void *surface) {
	ensure_real_symbols();
	draw_overlay();
	if (real_egl_swap_buffers)
		return real_egl_swap_buffers(dpy, surface);
	return 0;
}

extern "C" void *glXGetProcAddressARB(const unsigned char *name);

extern "C" void *glXGetProcAddress(const unsigned char *name) {
	ensure_real_symbols();
	if (name && strcmp((const char *)name, "glXSwapBuffers") == 0)
		return (void *)glXSwapBuffers;
	if (name && strcmp((const char *)name, "glXGetProcAddress") == 0)
		return (void *)glXGetProcAddress;
	if (name && strcmp((const char *)name, "glXGetProcAddressARB") == 0)
		return (void *)glXGetProcAddressARB;
	if (real_glx_get_proc_address)
		return real_glx_get_proc_address(name);
	return mangosu_hook_lookup((const char *)name);
}

extern "C" void *glXGetProcAddressARB(const unsigned char *name) {
	ensure_real_symbols();
	if (name && strcmp((const char *)name, "glXSwapBuffers") == 0)
		return (void *)glXSwapBuffers;
	if (real_glx_get_proc_address_arb)
		return real_glx_get_proc_address_arb(name);
	if (real_glx_get_proc_address)
		return real_glx_get_proc_address(name);
	return mangosu_hook_lookup((const char *)name);
}

#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wnonnull-compare"
extern "C" void *dlsym(void *handle, const char *symbol) {
	DlsymProc dlsym_fn = load_real_dlsym();
	if (symbol == nullptr) {
		if (dlsym_fn)
			return dlsym_fn(handle, symbol);
		return nullptr;
	}
	if (strcmp(symbol, "glXSwapBuffers") == 0)
		return (void *)glXSwapBuffers;
	if (strcmp(symbol, "eglSwapBuffers") == 0)
		return (void *)eglSwapBuffers;
	if (strcmp(symbol, "glXGetProcAddress") == 0)
		return (void *)glXGetProcAddress;
	if (strcmp(symbol, "glXGetProcAddressARB") == 0)
		return (void *)glXGetProcAddressARB;
	if (strcmp(symbol, "dlsym") == 0)
		return (void *)dlsym;
	if (dlsym_fn)
		return dlsym_fn(handle, symbol);
	return nullptr;
}
#pragma GCC diagnostic pop
