#include "gl_renderer.h"

#include <GL/gl.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

namespace {

#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER 0x8892
#endif
#ifndef GL_STATIC_DRAW
#define GL_STATIC_DRAW 0x88E4
#endif
#ifndef GL_FRAGMENT_SHADER
#define GL_FRAGMENT_SHADER 0x8B30
#endif
#ifndef GL_VERTEX_SHADER
#define GL_VERTEX_SHADER 0x8B31
#endif
#ifndef GL_COMPILE_STATUS
#define GL_COMPILE_STATUS 0x8B81
#endif
#ifndef GL_LINK_STATUS
#define GL_LINK_STATUS 0x8B82
#endif
#ifndef GL_INFO_LOG_LENGTH
#define GL_INFO_LOG_LENGTH 0x8B84
#endif
#ifndef GL_BGRA
#define GL_BGRA 0x80E1
#endif
#ifndef GL_TEXTURE0
#define GL_TEXTURE0 0x84C0
#endif
#ifndef GL_FUNC_ADD
#define GL_FUNC_ADD 0x8006
#endif
#ifndef GL_FRAMEBUFFER
#define GL_FRAMEBUFFER 0x8D40
#endif
#ifndef GL_DRAW_FRAMEBUFFER_BINDING
#define GL_DRAW_FRAMEBUFFER_BINDING 0x8CA6
#endif
#ifndef GL_UNPACK_ROW_LENGTH
#define GL_UNPACK_ROW_LENGTH 0x0CF2
#endif

using GlCreateShaderProc = GLuint (*)(GLenum);
using GlShaderSourceProc = void (*)(GLuint, GLsizei, const GLchar *const *,
									const GLint *);
using GlCompileShaderProc = void (*)(GLuint);
using GlGetShaderivProc = void (*)(GLuint, GLenum, GLint *);
using GlGetShaderInfoLogProc = void (*)(GLuint, GLsizei, GLsizei *, GLchar *);
using GlCreateProgramProc = GLuint (*)();
using GlAttachShaderProc = void (*)(GLuint, GLuint);
using GlLinkProgramProc = void (*)(GLuint);
using GlGetProgramivProc = void (*)(GLuint, GLenum, GLint *);
using GlGetProgramInfoLogProc = void (*)(GLuint, GLsizei, GLsizei *, GLchar *);
using GlUseProgramProc = void (*)(GLuint);
using GlDeleteShaderProc = void (*)(GLuint);
using GlGenVertexArraysProc = void (*)(GLsizei, GLuint *);
using GlBindVertexArrayProc = void (*)(GLuint);
using GlGenBuffersProc = void (*)(GLsizei, GLuint *);
using GlBindBufferProc = void (*)(GLenum, GLuint);
using GlBufferDataProc = void (*)(GLenum, GLsizeiptr, const void *, GLenum);
using GlEnableVertexAttribArrayProc = void (*)(GLuint);
using GlVertexAttribPointerProc = void (*)(GLuint, GLint, GLenum, GLboolean,
										   GLsizei, const void *);
using GlGetUniformLocationProc = GLint (*)(GLuint, const GLchar *);
using GlUniform2fProc = void (*)(GLint, GLfloat, GLfloat);
using GlUniform1iProc = void (*)(GLint, GLint);
using GlActiveTextureProc = void (*)(GLenum);
using GlDeleteProgramProc = void (*)(GLuint);
using GlDeleteBuffersProc = void (*)(GLsizei, const GLuint *);
using GlDeleteVertexArraysProc = void (*)(GLsizei, const GLuint *);
using GlGetIntegervProc = void (*)(GLenum, GLint *);
using GlGetBooleanvProc = void (*)(GLenum, GLboolean *);
using GlIsEnabledProc = GLboolean (*)(GLenum);
using GlBlendFuncSeparateProc = void (*)(GLenum, GLenum, GLenum, GLenum);
using GlBlendEquationProc = void (*)(GLenum);
using GlBindFramebufferProc = void (*)(GLenum, GLuint);
using GlViewportProc = void (*)(GLint, GLint, GLsizei, GLsizei);
using GlDisableProc = void (*)(GLenum);
using GlEnableProc = void (*)(GLenum);
using GlGenTexturesProc = void (*)(GLsizei, GLuint *);
using GlDeleteTexturesProc = void (*)(GLsizei, const GLuint *);
using GlBindTextureProc = void (*)(GLenum, GLuint);
using GlTexParameteriProc = void (*)(GLenum, GLenum, GLint);
using GlPixelStoreiProc = void (*)(GLenum, GLint);
using GlTexImage2DProc = void (*)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint,
								  GLenum, GLenum, const void *);
using GlTexSubImage2DProc = void (*)(GLenum, GLint, GLint, GLint, GLsizei,
									 GLsizei, GLenum, GLenum, const void *);
using GlDrawArraysProc = void (*)(GLenum, GLint, GLsizei);

struct GlApi {
	GlCreateShaderProc create_shader = nullptr;
	GlShaderSourceProc shader_source = nullptr;
	GlCompileShaderProc compile_shader = nullptr;
	GlGetShaderivProc get_shaderiv = nullptr;
	GlGetShaderInfoLogProc get_shader_info_log = nullptr;
	GlCreateProgramProc create_program = nullptr;
	GlAttachShaderProc attach_shader = nullptr;
	GlLinkProgramProc link_program = nullptr;
	GlGetProgramivProc get_programiv = nullptr;
	GlGetProgramInfoLogProc get_program_info_log = nullptr;
	GlUseProgramProc use_program = nullptr;
	GlDeleteShaderProc delete_shader = nullptr;
	GlGenVertexArraysProc gen_vertex_arrays = nullptr;
	GlBindVertexArrayProc bind_vertex_array = nullptr;
	GlGenBuffersProc gen_buffers = nullptr;
	GlBindBufferProc bind_buffer = nullptr;
	GlBufferDataProc buffer_data = nullptr;
	GlEnableVertexAttribArrayProc enable_vertex_attrib_array = nullptr;
	GlVertexAttribPointerProc vertex_attrib_pointer = nullptr;
	GlGetUniformLocationProc get_uniform_location = nullptr;
	GlUniform2fProc uniform_2f = nullptr;
	GlUniform1iProc uniform_1i = nullptr;
	GlActiveTextureProc active_texture = nullptr;
	GlDeleteProgramProc delete_program = nullptr;
	GlDeleteBuffersProc delete_buffers = nullptr;
	GlDeleteVertexArraysProc delete_vertex_arrays = nullptr;
	GlGetIntegervProc get_integerv = nullptr;
	GlGetBooleanvProc get_booleanv = nullptr;
	GlIsEnabledProc is_enabled = nullptr;
	GlBlendFuncSeparateProc blend_func_separate = nullptr;
	GlBlendEquationProc blend_equation = nullptr;
	GlBindFramebufferProc bind_framebuffer = nullptr;
	GlViewportProc viewport = nullptr;
	GlDisableProc disable = nullptr;
	GlEnableProc enable = nullptr;
	GlGenTexturesProc gen_textures = nullptr;
	GlDeleteTexturesProc delete_textures = nullptr;
	GlBindTextureProc bind_texture = nullptr;
	GlTexParameteriProc tex_parameteri = nullptr;
	GlPixelStoreiProc pixel_storei = nullptr;
	GlTexImage2DProc tex_image_2d = nullptr;
	GlTexSubImage2DProc tex_sub_image_2d = nullptr;
	GlDrawArraysProc draw_arrays = nullptr;
};

GlApi api;
GLint uniform_screen = -1;
GLint uniform_origin = -1;
GLint uniform_size = -1;
GLint uniform_tex = -1;
int api_loaded = 0;

extern "C" void *mangosu_hook_lookup(const char *name);

template <typename T> T load_proc(const char *name) {
	return reinterpret_cast<T>(mangosu_hook_lookup(name));
}

bool ensure_api() {
	if (api_loaded)
		return api.create_program != nullptr;
	api_loaded = 1;
	api.create_shader = load_proc<GlCreateShaderProc>("glCreateShader");
	api.shader_source = load_proc<GlShaderSourceProc>("glShaderSource");
	api.compile_shader = load_proc<GlCompileShaderProc>("glCompileShader");
	api.get_shaderiv = load_proc<GlGetShaderivProc>("glGetShaderiv");
	api.get_shader_info_log =
		load_proc<GlGetShaderInfoLogProc>("glGetShaderInfoLog");
	api.create_program = load_proc<GlCreateProgramProc>("glCreateProgram");
	api.attach_shader = load_proc<GlAttachShaderProc>("glAttachShader");
	api.link_program = load_proc<GlLinkProgramProc>("glLinkProgram");
	api.get_programiv = load_proc<GlGetProgramivProc>("glGetProgramiv");
	api.get_program_info_log =
		load_proc<GlGetProgramInfoLogProc>("glGetProgramInfoLog");
	api.use_program = load_proc<GlUseProgramProc>("glUseProgram");
	api.delete_shader = load_proc<GlDeleteShaderProc>("glDeleteShader");
	api.gen_vertex_arrays =
		load_proc<GlGenVertexArraysProc>("glGenVertexArrays");
	api.bind_vertex_array =
		load_proc<GlBindVertexArrayProc>("glBindVertexArray");
	api.gen_buffers = load_proc<GlGenBuffersProc>("glGenBuffers");
	api.bind_buffer = load_proc<GlBindBufferProc>("glBindBuffer");
	api.buffer_data = load_proc<GlBufferDataProc>("glBufferData");
	api.enable_vertex_attrib_array =
		load_proc<GlEnableVertexAttribArrayProc>("glEnableVertexAttribArray");
	api.vertex_attrib_pointer =
		load_proc<GlVertexAttribPointerProc>("glVertexAttribPointer");
	api.get_uniform_location =
		load_proc<GlGetUniformLocationProc>("glGetUniformLocation");
	api.uniform_2f = load_proc<GlUniform2fProc>("glUniform2f");
	api.uniform_1i = load_proc<GlUniform1iProc>("glUniform1i");
	api.active_texture = load_proc<GlActiveTextureProc>("glActiveTexture");
	api.delete_program = load_proc<GlDeleteProgramProc>("glDeleteProgram");
	api.delete_buffers = load_proc<GlDeleteBuffersProc>("glDeleteBuffers");
	api.delete_vertex_arrays =
		load_proc<GlDeleteVertexArraysProc>("glDeleteVertexArrays");
	api.get_integerv = load_proc<GlGetIntegervProc>("glGetIntegerv");
	api.get_booleanv = load_proc<GlGetBooleanvProc>("glGetBooleanv");
	api.is_enabled = load_proc<GlIsEnabledProc>("glIsEnabled");
	api.blend_func_separate =
		load_proc<GlBlendFuncSeparateProc>("glBlendFuncSeparate");
	api.blend_equation = load_proc<GlBlendEquationProc>("glBlendEquation");
	api.bind_framebuffer =
		load_proc<GlBindFramebufferProc>("glBindFramebuffer");
	api.viewport = load_proc<GlViewportProc>("glViewport");
	api.disable = load_proc<GlDisableProc>("glDisable");
	api.enable = load_proc<GlEnableProc>("glEnable");
	api.gen_textures = load_proc<GlGenTexturesProc>("glGenTextures");
	api.delete_textures = load_proc<GlDeleteTexturesProc>("glDeleteTextures");
	api.bind_texture = load_proc<GlBindTextureProc>("glBindTexture");
	api.tex_parameteri = load_proc<GlTexParameteriProc>("glTexParameteri");
	api.pixel_storei = load_proc<GlPixelStoreiProc>("glPixelStorei");
	api.tex_image_2d = load_proc<GlTexImage2DProc>("glTexImage2D");
	api.tex_sub_image_2d = load_proc<GlTexSubImage2DProc>("glTexSubImage2D");
	api.draw_arrays = load_proc<GlDrawArraysProc>("glDrawArrays");
	return api.create_shader && api.shader_source && api.compile_shader &&
		   api.get_shaderiv && api.create_program && api.attach_shader &&
		   api.link_program && api.get_programiv && api.use_program &&
		   api.gen_vertex_arrays && api.bind_vertex_array && api.gen_buffers &&
		   api.bind_buffer && api.buffer_data &&
		   api.enable_vertex_attrib_array && api.vertex_attrib_pointer &&
		   api.get_uniform_location && api.uniform_2f && api.uniform_1i &&
		   api.active_texture && api.get_integerv && api.get_booleanv &&
		   api.is_enabled && api.blend_func_separate && api.blend_equation &&
		   api.viewport && api.disable && api.enable && api.gen_textures &&
		   api.delete_textures && api.bind_texture && api.tex_parameteri &&
		   api.pixel_storei && api.tex_image_2d && api.tex_sub_image_2d &&
		   api.draw_arrays;
}

GLuint compile_shader(GLenum type, const char *source) {
	GLuint shader = api.create_shader(type);
	api.shader_source(shader, 1, &source, NULL);
	api.compile_shader(shader);
	GLint ok = 0;
	api.get_shaderiv(shader, GL_COMPILE_STATUS, &ok);
	if (ok == GL_TRUE)
		return shader;
	char log[512];
	GLsizei length = 0;
	if (api.get_shader_info_log)
		api.get_shader_info_log(shader, sizeof(log), &length, log);
	else
		log[0] = '\0';
	fprintf(stderr, "mangosu hook: shader compile failed: %s\n", log);
	if (api.delete_shader)
		api.delete_shader(shader);
	return 0;
}

const char *vertex_source = "#version 120\n"
							"attribute vec2 a_pos;\n"
							"attribute vec2 a_uv;\n"
							"varying vec2 v_uv;\n"
							"uniform vec2 u_screen;\n"
							"uniform vec2 u_origin;\n"
							"uniform vec2 u_size;\n"
							"void main() {\n"
							"  vec2 px = u_origin + a_pos * u_size;\n"
							"  vec2 ndc = vec2((px.x / u_screen.x) * 2.0 - "
							"1.0, 1.0 - (px.y / u_screen.y) * 2.0);\n"
							"  gl_Position = vec4(ndc, 0.0, 1.0);\n"
							"  v_uv = a_uv;\n"
							"}\n";

const char *fragment_source = "#version 120\n"
							  "varying vec2 v_uv;\n"
							  "uniform sampler2D u_tex;\n"
							  "void main() {\n"
							  "  gl_FragColor = texture2D(u_tex, v_uv);\n"
							  "}\n";

} // namespace

extern "C" void mangosu_gl_renderer_init(MangosuGlRenderer *renderer) {
	memset(renderer, 0, sizeof(*renderer));
}

extern "C" void mangosu_gl_renderer_destroy(MangosuGlRenderer *renderer) {
	if (!renderer->initialized)
		return;
	if (api.delete_program && renderer->program)
		api.delete_program(renderer->program);
	if (api.delete_buffers && renderer->vbo)
		api.delete_buffers(1, &renderer->vbo);
	if (api.delete_vertex_arrays && renderer->vao)
		api.delete_vertex_arrays(1, &renderer->vao);
	for (int i = 0; i < 8; ++i) {
		if (renderer->textures[i])
			api.delete_textures(1, &renderer->textures[i]);
	}
	memset(renderer, 0, sizeof(*renderer));
}

static bool ensure_program(MangosuGlRenderer *renderer) {
	if (renderer->initialized)
		return renderer->program != 0;
	renderer->initialized = 1;
	if (!ensure_api()) {
		fprintf(stderr, "mangosu hook: missing GL symbols\n");
		return false;
	}
	GLuint vs = compile_shader(GL_VERTEX_SHADER, vertex_source);
	GLuint fs = compile_shader(GL_FRAGMENT_SHADER, fragment_source);
	if (!vs || !fs)
		return false;
	renderer->program = api.create_program();
	api.attach_shader(renderer->program, vs);
	api.attach_shader(renderer->program, fs);
	api.link_program(renderer->program);
	if (api.delete_shader) {
		api.delete_shader(vs);
		api.delete_shader(fs);
	}
	GLint ok = 0;
	api.get_programiv(renderer->program, GL_LINK_STATUS, &ok);
	if (ok != GL_TRUE) {
		char log[512];
		GLsizei length = 0;
		if (api.get_program_info_log)
			api.get_program_info_log(renderer->program, sizeof(log), &length,
									 log);
		else
			log[0] = '\0';
		fprintf(stderr, "mangosu hook: program link failed: %s\n", log);
		return false;
	}

	uniform_screen = api.get_uniform_location(renderer->program, "u_screen");
	uniform_origin = api.get_uniform_location(renderer->program, "u_origin");
	uniform_size = api.get_uniform_location(renderer->program, "u_size");
	uniform_tex = api.get_uniform_location(renderer->program, "u_tex");

	api.gen_vertex_arrays(1, &renderer->vao);
	api.bind_vertex_array(renderer->vao);
	api.gen_buffers(1, &renderer->vbo);
	api.bind_buffer(GL_ARRAY_BUFFER, renderer->vbo);
	const float vertices[] = {
		// pos   // uv
		0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f,
		0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f,
	};
	api.buffer_data(GL_ARRAY_BUFFER, sizeof(vertices), vertices,
					GL_STATIC_DRAW);
	api.enable_vertex_attrib_array(0);
	api.vertex_attrib_pointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
							  (void *)0);
	api.enable_vertex_attrib_array(1);
	api.vertex_attrib_pointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
							  (void *)(2 * sizeof(float)));
	api.bind_buffer(GL_ARRAY_BUFFER, 0);
	api.bind_vertex_array(0);
	return true;
}

extern "C" void
mangosu_gl_renderer_draw(MangosuGlRenderer *renderer, unsigned int panel_index,
						 const unsigned char *bgra, uint32_t width,
						 uint32_t height, uint32_t stride, int32_t x, int32_t y,
						 uint32_t screen_width, uint32_t screen_height,
						 int upload_pixels) {
	if (!renderer || !bgra || width == 0 || height == 0 || screen_width == 0 ||
		screen_height == 0)
		return;
	if (panel_index >= 8)
		return;
	if (!ensure_program(renderer) || renderer->program == 0)
		return;

	// save state
	GLint prev_program = 0;
	GLint prev_vao = 0;
	GLint prev_array_buffer = 0;
	GLint prev_active_texture = 0;
	GLint prev_texture = 0;
	GLint prev_viewport[4] = {0, 0, 0, 0};
	GLint prev_framebuffer = 0;
	GLint prev_scissor_box[4] = {0, 0, 0, 0};
	GLint prev_blend_src_rgb = 0, prev_blend_dst_rgb = 0,
		  prev_blend_src_alpha = 0, prev_blend_dst_alpha = 0;
	GLint prev_blend_equation_rgb = 0, prev_blend_equation_alpha = 0;
	GLint prev_unpack_alignment = 4;
	GLint prev_unpack_row_length = 0;
	GLboolean blend_enabled = GL_FALSE;
	GLboolean depth_enabled = GL_FALSE;
	GLboolean scissor_enabled = GL_FALSE;
	GLboolean cull_enabled = GL_FALSE;

	api.get_integerv(GL_CURRENT_PROGRAM, &prev_program);
	api.get_integerv(GL_VERTEX_ARRAY_BINDING, &prev_vao);
	api.get_integerv(GL_ARRAY_BUFFER_BINDING, &prev_array_buffer);
	api.get_integerv(GL_ACTIVE_TEXTURE, &prev_active_texture);
	api.get_integerv(GL_VIEWPORT, prev_viewport);
	api.get_integerv(GL_DRAW_FRAMEBUFFER_BINDING, &prev_framebuffer);
	api.get_integerv(GL_SCISSOR_BOX, prev_scissor_box);
	api.get_integerv(GL_BLEND_SRC_RGB, &prev_blend_src_rgb);
	api.get_integerv(GL_BLEND_DST_RGB, &prev_blend_dst_rgb);
	api.get_integerv(GL_BLEND_SRC_ALPHA, &prev_blend_src_alpha);
	api.get_integerv(GL_BLEND_DST_ALPHA, &prev_blend_dst_alpha);
	api.get_integerv(GL_BLEND_EQUATION_RGB, &prev_blend_equation_rgb);
	api.get_integerv(GL_BLEND_EQUATION_ALPHA, &prev_blend_equation_alpha);
	api.get_integerv(GL_UNPACK_ALIGNMENT, &prev_unpack_alignment);
	api.get_integerv(GL_UNPACK_ROW_LENGTH, &prev_unpack_row_length);
	blend_enabled = api.is_enabled(GL_BLEND);
	depth_enabled = api.is_enabled(GL_DEPTH_TEST);
	scissor_enabled = api.is_enabled(GL_SCISSOR_TEST);
	cull_enabled = api.is_enabled(GL_CULL_FACE);

	api.active_texture(GL_TEXTURE0);
	api.get_integerv(GL_TEXTURE_BINDING_2D, &prev_texture);

	// setup
	if (api.bind_framebuffer)
		api.bind_framebuffer(GL_FRAMEBUFFER, 0);
	api.viewport(prev_viewport[0], prev_viewport[1], prev_viewport[2],
				 prev_viewport[3]);
	if (scissor_enabled)
		api.disable(GL_SCISSOR_TEST);
	if (depth_enabled)
		api.disable(GL_DEPTH_TEST);
	if (cull_enabled)
		api.disable(GL_CULL_FACE);
	if (!blend_enabled)
		api.enable(GL_BLEND);
	api.blend_func_separate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE,
							GL_ONE_MINUS_SRC_ALPHA);
	api.blend_equation(GL_FUNC_ADD);

	if (!renderer->textures[panel_index]) {
		api.gen_textures(1, &renderer->textures[panel_index]);
		renderer->tex_width[panel_index] = 0;
		renderer->tex_height[panel_index] = 0;
	}
	api.bind_texture(GL_TEXTURE_2D, renderer->textures[panel_index]);
	api.tex_parameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	api.tex_parameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	api.tex_parameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	api.tex_parameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	if (upload_pixels || renderer->tex_width[panel_index] != (int)width ||
		renderer->tex_height[panel_index] != (int)height) {
		api.pixel_storei(GL_UNPACK_ALIGNMENT, 4);
		/* row length in pixels; stride is bytes */
		api.pixel_storei(GL_UNPACK_ROW_LENGTH, (GLint)(stride / 4));
		if (renderer->tex_width[panel_index] != (int)width ||
			renderer->tex_height[panel_index] != (int)height) {
			api.tex_image_2d(GL_TEXTURE_2D, 0, GL_RGBA8, (GLsizei)width,
							 (GLsizei)height, 0, GL_BGRA, GL_UNSIGNED_BYTE,
							 bgra);
			renderer->tex_width[panel_index] = (int)width;
			renderer->tex_height[panel_index] = (int)height;
		} else {
			api.tex_sub_image_2d(GL_TEXTURE_2D, 0, 0, 0, (GLsizei)width,
								 (GLsizei)height, GL_BGRA, GL_UNSIGNED_BYTE,
								 bgra);
		}
		api.pixel_storei(GL_UNPACK_ROW_LENGTH, prev_unpack_row_length);
		api.pixel_storei(GL_UNPACK_ALIGNMENT, prev_unpack_alignment);
	}

	api.use_program(renderer->program);
	api.bind_vertex_array(renderer->vao);
	{
		float target_w = (float)prev_viewport[2];
		float target_h = (float)prev_viewport[3];
		float ref_w = screen_width > 0 ? (float)screen_width : target_w;
		float ref_h = screen_height > 0 ? (float)screen_height : target_h;
		float sx = ref_w > 0.0f ? (target_w / ref_w) : 1.0f;
		float sy = ref_h > 0.0f ? (target_h / ref_h) : 1.0f;
		api.uniform_2f(uniform_screen, target_w, target_h);
		api.uniform_2f(uniform_origin, (float)x * sx, (float)y * sy);
		api.uniform_2f(uniform_size, (float)width * sx, (float)height * sy);
	}
	api.uniform_1i(uniform_tex, 0);
	api.draw_arrays(GL_TRIANGLES, 0, 6);

	// restore
	api.bind_vertex_array((GLuint)prev_vao);
	api.bind_buffer(GL_ARRAY_BUFFER, (GLuint)prev_array_buffer);
	api.use_program((GLuint)prev_program);
	api.bind_texture(GL_TEXTURE_2D, (GLuint)prev_texture);
	api.active_texture((GLenum)prev_active_texture);
	api.blend_func_separate(
		(GLenum)prev_blend_src_rgb, (GLenum)prev_blend_dst_rgb,
		(GLenum)prev_blend_src_alpha, (GLenum)prev_blend_dst_alpha);
	api.blend_equation((GLenum)prev_blend_equation_rgb);
	(void)prev_blend_equation_alpha;
	if (blend_enabled)
		api.enable(GL_BLEND);
	else
		api.disable(GL_BLEND);
	if (depth_enabled)
		api.enable(GL_DEPTH_TEST);
	if (cull_enabled)
		api.enable(GL_CULL_FACE);
	if (scissor_enabled)
		api.enable(GL_SCISSOR_TEST);
	api.viewport(prev_viewport[0], prev_viewport[1], prev_viewport[2],
				 prev_viewport[3]);
	if (api.bind_framebuffer)
		api.bind_framebuffer(GL_FRAMEBUFFER, (GLuint)prev_framebuffer);
	(void)prev_scissor_box;
}
