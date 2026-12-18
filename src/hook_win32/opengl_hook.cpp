#ifdef _WIN32

#include "hook_win32/opengl_hook.h"
#include "hook_win32/overlay_renderer.h"
#include <MinHook.h>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <gl/GL.h>
#include <windows.h>

namespace mangosu::hook {
namespace {

using SwapBuffersFn = BOOL(WINAPI *)(HDC);
SwapBuffersFn original_swap_buffers = nullptr;
OverlayRenderer renderer;

BOOL WINAPI swap_buffers_hook(HDC hdc) {
	if (hdc) {
		HWND hwnd = WindowFromDC(hdc);
		RECT rect{};
		if (hwnd && GetClientRect(hwnd, &rect)) {
			const unsigned width =
				static_cast<unsigned>(rect.right - rect.left);
			const unsigned height =
				static_cast<unsigned>(rect.bottom - rect.top);
			if (width > 0 && height > 0)
				renderer.render_opengl(width, height);
		}
	}
	return original_swap_buffers ? original_swap_buffers(hdc) : FALSE;
}

} // namespace

bool install_opengl_hook() {
	HMODULE opengl32 = GetModuleHandleW(L"opengl32.dll");
	if (!opengl32)
		opengl32 = LoadLibraryW(L"opengl32.dll");
	if (!opengl32)
		return false;

	void *target =
		reinterpret_cast<void *>(GetProcAddress(opengl32, "wglSwapBuffers"));
	if (!target)
		return false;
	if (MH_CreateHook(target, reinterpret_cast<void *>(&swap_buffers_hook),
					  reinterpret_cast<void **>(&original_swap_buffers)) !=
		MH_OK)
		return false;
	return MH_EnableHook(target) == MH_OK;
}

} // namespace mangosu::hook

#endif
