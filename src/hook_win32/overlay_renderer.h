#ifndef MANGOSU_HOOK_WIN32_OVERLAY_RENDERER_H
#define MANGOSU_HOOK_WIN32_OVERLAY_RENDERER_H

#ifdef _WIN32

#include "ipc/shared_memory_reader.h"
#include "ipc/shared_overlay.h"
#include <array>
#include <cstdint>
#include <vector>

struct ID3D11Device;
struct ID3D11DeviceContext;
struct IDXGISwapChain;
struct IDirect3DDevice9;
struct IDirect3DTexture9;

namespace mangosu::hook {

class OverlayRenderer {
  public:
	bool initialize_d3d11(ID3D11Device *device);
	void render_d3d11(ID3D11Device *device, ID3D11DeviceContext *context,
					  IDXGISwapChain *swap_chain, unsigned width,
					  unsigned height);

	bool initialize_d3d9(IDirect3DDevice9 *device);
	void render_d3d9(IDirect3DDevice9 *device, unsigned width, unsigned height);
	void on_d3d9_reset();
	void on_d3d9_reset_success();

	void render_opengl(unsigned width, unsigned height);

  private:
	struct FrameSnapshot {
		ipc::ShmOverlayHeader header{};
		std::array<std::vector<std::uint8_t>, ipc::kMaxPanels> pixels;
	};

	ipc::SharedOverlayReader reader_;
	bool reader_open_ = false;

	void ensure_reader();
	bool copy_snapshot(FrameSnapshot &out);
};

} // namespace mangosu::hook

#endif
#endif
