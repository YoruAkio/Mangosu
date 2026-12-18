#ifdef _WIN32

#include "hook_win32/d3d11_hook.h"
#include "hook_win32/d3d9_hook.h"
#include "hook_win32/opengl_hook.h"
#include <MinHook.h>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace mangosu::hook {
namespace {

DWORD WINAPI init_thread(void *) {
	if (MH_Initialize() != MH_OK)
		return 0;

	install_d3d11_hook();
	install_d3d9_hook();
	install_opengl_hook();
	return 0;
}

} // namespace
} // namespace mangosu::hook

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, LPVOID) {
	if (reason == DLL_PROCESS_ATTACH) {
		DisableThreadLibraryCalls(instance);
		HANDLE thread = CreateThread(nullptr, 0, mangosu::hook::init_thread,
									 nullptr, 0, nullptr);
		if (thread)
			CloseHandle(thread);
	} else if (reason == DLL_PROCESS_DETACH) {
		MH_Uninitialize();
	}
	return TRUE;
}

#endif
