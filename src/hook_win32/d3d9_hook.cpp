#ifdef _WIN32

#include "hook_win32/d3d9_hook.h"
#include "hook_win32/overlay_renderer.h"
#include <MinHook.h>
#include <d3d9.h>

namespace mangosu::hook {
namespace {

using PresentFn = HRESULT(WINAPI *)(IDirect3DDevice9 *, const RECT *,
									const RECT *, HWND, const RGNDATA *);
using EndSceneFn = HRESULT(WINAPI *)(IDirect3DDevice9 *);

PresentFn original_present = nullptr;
EndSceneFn original_end_scene = nullptr;
OverlayRenderer renderer;

void render(IDirect3DDevice9 *device) {
	if (!device)
		return;
	IDirect3DSurface9 *backbuffer = nullptr;
	if (FAILED(
			device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backbuffer)))
		return;
	D3DSURFACE_DESC desc{};
	const HRESULT hr = backbuffer->GetDesc(&desc);
	backbuffer->Release();
	if (FAILED(hr))
		return;
	renderer.render_d3d9(device, desc.Width, desc.Height);
}

HRESULT WINAPI present_hook(IDirect3DDevice9 *device, const RECT *src,
							const RECT *dst, HWND wnd, const RGNDATA *dirty) {
	render(device);
	return original_present ? original_present(device, src, dst, wnd, dirty)
							: D3D_OK;
}

HRESULT WINAPI end_scene_hook(IDirect3DDevice9 *device) {
	// some apps call Present but endscene is a safe fallback point
	// avoid double-draw by relying on renderer's sequence/upload checks
	return original_end_scene ? original_end_scene(device) : D3D_OK;
}

void *find_present_target(void **end_scene_out) {
	HMODULE d3d9 = GetModuleHandleW(L"d3d9.dll");
	if (!d3d9)
		d3d9 = LoadLibraryW(L"d3d9.dll");
	if (!d3d9)
		return nullptr;

	using Direct3DCreate9Fn = IDirect3D9 *(WINAPI *)(UINT);
	auto create = reinterpret_cast<Direct3DCreate9Fn>(
		GetProcAddress(d3d9, "Direct3DCreate9"));
	if (!create)
		return nullptr;

	IDirect3D9 *d3d = create(D3D_SDK_VERSION);
	if (!d3d)
		return nullptr;

	D3DPRESENT_PARAMETERS params{};
	params.Windowed = TRUE;
	params.SwapEffect = D3DSWAPEFFECT_DISCARD;
	params.hDeviceWindow = GetDesktopWindow();
	params.BackBufferFormat = D3DFMT_UNKNOWN;

	IDirect3DDevice9 *device = nullptr;
	HRESULT hr = d3d->CreateDevice(
		D3DADAPTER_DEFAULT, D3DDEVTYPE_NULLREF, params.hDeviceWindow,
		D3DCREATE_SOFTWARE_VERTEXPROCESSING, &params, &device);
	if (FAILED(hr) || !device) {
		// try hardware with desktop window
		hr = d3d->CreateDevice(
			D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, params.hDeviceWindow,
			D3DCREATE_SOFTWARE_VERTEXPROCESSING, &params, &device);
	}
	if (FAILED(hr) || !device) {
		d3d->Release();
		return nullptr;
	}

	void **vtable = *reinterpret_cast<void ***>(device);
	void *present = vtable[17];
	if (end_scene_out)
		*end_scene_out = vtable[42];
	device->Release();
	d3d->Release();
	return present;
}

} // namespace

bool install_d3d9_hook() {
	void *end_scene_target = nullptr;
	void *target = find_present_target(&end_scene_target);
	if (!target)
		return false;
	if (MH_CreateHook(target, reinterpret_cast<void *>(&present_hook),
					  reinterpret_cast<void **>(&original_present)) != MH_OK)
		return false;
	if (MH_EnableHook(target) != MH_OK)
		return false;

	if (end_scene_target) {
		if (MH_CreateHook(
				end_scene_target, reinterpret_cast<void *>(&end_scene_hook),
				reinterpret_cast<void **>(&original_end_scene)) == MH_OK)
			MH_EnableHook(end_scene_target);
	}
	return true;
}

} // namespace mangosu::hook

#endif
