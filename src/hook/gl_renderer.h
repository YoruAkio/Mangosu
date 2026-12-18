#ifndef MANGOSU_HOOK_GL_RENDERER_H
#define MANGOSU_HOOK_GL_RENDERER_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MangosuGlRenderer {
	unsigned int program;
	unsigned int vao;
	unsigned int vbo;
	unsigned int textures[8];
	int tex_width[8];
	int tex_height[8];
	int initialized;
	int failed;
} MangosuGlRenderer;

void mangosu_gl_renderer_init(MangosuGlRenderer *renderer);
void mangosu_gl_renderer_destroy(MangosuGlRenderer *renderer);
void mangosu_gl_renderer_draw(MangosuGlRenderer *renderer,
							  unsigned int panel_index,
							  const unsigned char *bgra, uint32_t width,
							  uint32_t height, uint32_t stride, int32_t x,
							  int32_t y, uint32_t screen_width,
							  uint32_t screen_height, int upload_pixels);

#ifdef __cplusplus
}
#endif

#endif
