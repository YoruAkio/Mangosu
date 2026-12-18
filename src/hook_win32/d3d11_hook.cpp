#ifdef _WIN32

#include "hook_win32/d3d11_hook.h"
#include "hook_win32/overlay_renderer.h"
#include <MinHook.h>
#include <d3d11.h>
#include <dxgi.h>

namespace mangosu::hook {
namespace {

using PresentFn = HRESULT(WINAPI *)(IDXGISwapChain *, UINT, UINT);
PresentFn original_present = nullptr;
OverlayRenderer renderer;
bool initialized = false;

HRESULT WINAPI present_hook(IDXGISwapChain *swap_chain, UINT sync_interval,
							UINT flags) {
	if (swap_chain && (flags & DXGI_PRESENT_TEST) == 0) {
		ID3D11Device *device = nullptr;
		if (SUCCEEDED(swap_chain->GetDevice(
				__uuidof(ID3D11Device), reinterpret_cast<void **>(&device))) &&
			device) {
			ID3D11DeviceContext *context = nullptr;
			device->GetImmediateContext(&context);
			if (context) {
				if (!initialized) {
					renderer.initialize_d3d11(device);
					initialized = true;
				}
				DXGI_SWAP_CHAIN_DESC desc{};
				if (SUCCEEDED(swap_chain->GetDesc(&desc)))
					renderer.render_d3d11(device, context, swap_chain,
										  desc.BufferDesc.Width,
										  desc.BufferDesc.Height);
				context->Release();
			}
			device->Release();
		}
	}
	return original_present ? original_present(swap_chain, sync_interval, flags)
							: DXGI_ERROR_INVALID_CALL;
}

void *find_present_target() {
	HMODULE d3d11 = GetModuleHandleW(L"d3d11.dll");
	if (!d3d11)
		return nullptr;

	DXGI_SWAP_CHAIN_DESC sd{};
	sd.BufferCount = 1;
	sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	sd.OutputWindow = GetDesktopWindow();
	sd.SampleDesc.Count = 1;
	sd.Windowed = TRUE;
	sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

	IDXGISwapChain *swap_chain = nullptr;
	ID3D11Device *device = nullptr;
	ID3D11DeviceContext *context = nullptr;
	D3D_FEATURE_LEVEL level = D3D_FEATURE_LEVEL_11_0;

	typedef HRESULT(WINAPI * D3D11CreateDeviceAndSwapChainFn)(
		IDXGIAdapter *, D3D_DRIVER_TYPE, HMODULE, UINT,
		const D3D_FEATURE_LEVEL *, UINT, UINT, const DXGI_SWAP_CHAIN_DESC *,
		IDXGISwapChain **, ID3D11Device **, D3D_FEATURE_LEVEL *,
		ID3D11DeviceContext **);
	auto create = reinterpret_cast<D3D11CreateDeviceAndSwapChainFn>(
		GetProcAddress(d3d11, "D3D11CreateDeviceAndSwapChain"));
	if (!create)
		return nullptr;

	HRESULT hr =
		create(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, &level, 1,
			   D3D11_SDK_VERSION, &sd, &swap_chain, &device, &level, &context);
	if (FAILED(hr) || !swap_chain)
		return nullptr;

	void **vtable = *reinterpret_cast<void ***>(swap_chain);
	void *target = vtable[8]; // Present

	if (context)
		context->Release();
	if (device)
		device->Release();
	swap_chain->Release();
	return target;
}

} // namespace

bool install_d3d11_hook() {
	void *target = find_present_target();
	if (!target)
		return false;
	if (MH_CreateHook(target, reinterpret_cast<void *>(&present_hook),
					  reinterpret_cast<void **>(&original_present)) != MH_OK)
		return false;
	return MH_EnableHook(target) == MH_OK;
}

} // namespace mangosu::hook

#endif
