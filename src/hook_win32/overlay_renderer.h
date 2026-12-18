#ifndef MANGOSU_HOOK_WIN32_OVERLAY_RENDERER_H
#define MANGOSU_HOOK_WIN32_OVERLAY_RENDERER_H

#ifdef _WIN32

#include "ipc/shared_memory_reader.h"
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

	void render_opengl(unsigned width, unsigned height);

  private:
	struct PanelTexture {
		unsigned width = 0;
		unsigned height = 0;
		void *texture = nullptr; // ID3D11Texture2D* or IDirect3DTexture9*
		void *srv = nullptr;	 // ID3D11ShaderResourceView*
	};

	ipc::SharedOverlayReader reader_;
	std::uint32_t last_sequence_ = 0;
	bool reader_open_ = false;
	std::vector<PanelTexture> panels_;

	void ensure_reader();
};

} // namespace mangosu::hook

#endif
#endif
