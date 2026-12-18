#ifdef _WIN32

#include "hook_win32/overlay_renderer.h"
#include "ipc/shared_overlay.h"
#include <GL/gl.h>
#include <algorithm>
#include <cstring>
#include <d3d11.h>
#include <d3d9.h>
#include <dxgi.h>

namespace mangosu::hook {
namespace {

struct Vertex {
	float x;
	float y;
	float z;
	float w;
	float u;
	float v;
};

const char kVsSrc[] =
	"struct VIn { float2 pos: POSITION; float2 uv: TEXCOORD0; };"
	"struct VOut { float4 pos: SV_POSITION; float2 uv: TEXCOORD0; };"
	"VOut main(VIn i) { VOut o; o.pos = float4(i.pos.xy, 0.0f, 1.0f); o.uv = "
	"i.uv; return o; }";

const char kPsSrc[] =
	"Texture2D tex0 : register(t0);"
	"SamplerState samp0 : register(s0);"
	"struct VOut { float4 pos: SV_POSITION; float2 uv: TEXCOORD0; };"
	"float4 main(VOut i) : SV_Target { return tex0.Sample(samp0, i.uv); }";

using D3DCompileFn = HRESULT(WINAPI *)(LPCVOID, SIZE_T, LPCSTR, const void *,
									   void *, LPCSTR, LPCSTR, UINT, UINT,
									   ID3DBlob **, ID3DBlob **);

D3DCompileFn load_d3dcompile() {
	static D3DCompileFn fn = nullptr;
	static bool tried = false;
	if (tried)
		return fn;
	tried = true;
	HMODULE mod = LoadLibraryW(L"d3dcompiler_47.dll");
	if (!mod)
		mod = LoadLibraryW(L"d3dcompiler_43.dll");
	if (!mod)
		return nullptr;
	fn = reinterpret_cast<D3DCompileFn>(GetProcAddress(mod, "D3DCompile"));
	return fn;
}

bool compile_shader(const char *src, const char *entry, const char *target,
					ID3DBlob **blob) {
	D3DCompileFn compile = load_d3dcompile();
	if (!compile)
		return false;
	ID3DBlob *error = nullptr;
	HRESULT hr = compile(src, std::strlen(src), nullptr, nullptr, nullptr,
						 entry, target, 0, 0, blob, &error);
	if (FAILED(hr)) {
		if (error)
			error->Release();
		return false;
	}
	if (error)
		error->Release();
	return true;
}

struct D3D11State {
	ID3D11Device *device = nullptr;
	ID3D11VertexShader *vs = nullptr;
	ID3D11PixelShader *ps = nullptr;
	ID3D11InputLayout *layout = nullptr;
	ID3D11Buffer *vb = nullptr;
	ID3D11SamplerState *sampler = nullptr;
	ID3D11BlendState *blend = nullptr;
	ID3D11RasterizerState *rasterizer = nullptr;
	ID3D11DepthStencilState *depth = nullptr;
	ID3D11Texture2D *textures[ipc::kMaxPanels] = {};
	ID3D11ShaderResourceView *srvs[ipc::kMaxPanels] = {};
	unsigned tex_w[ipc::kMaxPanels] = {};
	unsigned tex_h[ipc::kMaxPanels] = {};
	std::uint32_t uploaded_sequence[ipc::kMaxPanels] = {};
};

D3D11State g_d3d11;
std::uint32_t g_d3d11_sequence = 0;

template <typename T> void safe_release(T *&ptr) {
	if (ptr) {
		ptr->Release();
		ptr = nullptr;
	}
}

void release_panel_texture(std::size_t i) {
	safe_release(g_d3d11.srvs[i]);
	safe_release(g_d3d11.textures[i]);
	g_d3d11.tex_w[i] = 0;
	g_d3d11.tex_h[i] = 0;
	g_d3d11.uploaded_sequence[i] = 0;
}

void release_d3d11_state() {
	for (std::size_t i = 0; i < ipc::kMaxPanels; i++)
		release_panel_texture(i);
	safe_release(g_d3d11.vs);
	safe_release(g_d3d11.ps);
	safe_release(g_d3d11.layout);
	safe_release(g_d3d11.vb);
	safe_release(g_d3d11.sampler);
	safe_release(g_d3d11.blend);
	safe_release(g_d3d11.rasterizer);
	safe_release(g_d3d11.depth);
	g_d3d11.device = nullptr;
	g_d3d11_sequence = 0;
}

bool ensure_panel_texture(ID3D11Device *device, std::size_t i, unsigned w,
						  unsigned h) {
	if (g_d3d11.textures[i] && g_d3d11.tex_w[i] == w && g_d3d11.tex_h[i] == h)
		return true;
	release_panel_texture(i);
	D3D11_TEXTURE2D_DESC desc{};
	desc.Width = w;
	desc.Height = h;
	desc.MipLevels = 1;
	desc.ArraySize = 1;
	desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
	desc.SampleDesc.Count = 1;
	desc.Usage = D3D11_USAGE_DYNAMIC;
	desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
	desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
	if (FAILED(device->CreateTexture2D(&desc, nullptr, &g_d3d11.textures[i])))
		return false;
	D3D11_SHADER_RESOURCE_VIEW_DESC srv{};
	srv.Format = desc.Format;
	srv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
	srv.Texture2D.MipLevels = 1;
	if (FAILED(device->CreateShaderResourceView(g_d3d11.textures[i], &srv,
												&g_d3d11.srvs[i]))) {
		release_panel_texture(i);
		return false;
	}
	g_d3d11.tex_w[i] = w;
	g_d3d11.tex_h[i] = h;
	return true;
}

struct GLPanelTexture {
	GLuint id = 0;
	unsigned w = 0;
	unsigned h = 0;
	std::uint32_t uploaded_sequence = 0;
};

GLPanelTexture g_gl_textures[ipc::kMaxPanels];
std::uint32_t g_gl_sequence = 0;

void release_gl_texture(std::size_t i) {
	if (g_gl_textures[i].id != 0) {
		glDeleteTextures(1, &g_gl_textures[i].id);
		g_gl_textures[i] = {};
	}
}

} // namespace

void OverlayRenderer::ensure_reader() {
	if (reader_open_)
		return;
	std::string error;
	reader_open_ = reader_.open(error);
}

bool OverlayRenderer::copy_snapshot(FrameSnapshot &out) {
	ensure_reader();
	const ipc::ShmOverlayHeader *header = reader_.header();
	if (!header)
		return false;

	const std::uint32_t pid = header->producer_pid;
	if (pid != 0) {
		HANDLE process =
			OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid);
		if (!process)
			return false;
		DWORD code = STILL_ACTIVE;
		const bool alive = GetExitCodeProcess(process, &code) && code == STILL_ACTIVE;
		CloseHandle(process);
		if (!alive)
			return false;
	}

	for (int attempt = 0; attempt < 3; attempt++) {
		const std::uint32_t start = header->sequence;
		if (start == 0)
			return false;

		ipc::ShmOverlayHeader local = *header;
		if (local.magic != ipc::kSharedOverlayMagic ||
			local.version != ipc::kSharedOverlayVersion)
			return false;
		if (local.panel_count > ipc::kMaxPanels)
			local.panel_count = ipc::kMaxPanels;

		bool ok = true;
		for (std::size_t i = 0; i < local.panel_count; i++) {
			const ipc::ShmPanelHeader &panel = local.panels[i];
			out.pixels[i].clear();
			if (!panel.visible || panel.width == 0 || panel.height == 0 ||
				panel.stride == 0)
				continue;

			const std::size_t bytes =
				static_cast<std::size_t>(panel.stride) * panel.height;
			if (panel.data_offset + bytes >
				ipc::shared_overlay_total_size()) {
				ok = false;
				break;
			}
			const std::uint8_t *pixels = reader_.panel_pixels(panel);
			if (!pixels) {
				ok = false;
				break;
			}
			out.pixels[i].assign(pixels, pixels + bytes);
		}
		for (std::size_t i = local.panel_count; i < ipc::kMaxPanels; i++)
			out.pixels[i].clear();

		const std::uint32_t end = header->sequence;
		if (ok && end == start && (end & 1u) == 0u) {
			out.header = local;
			return true;
		}
	}
	return false;
}

bool OverlayRenderer::initialize_d3d11(ID3D11Device *device) {
	if (!device)
		return false;
	if (g_d3d11.device == device && g_d3d11.vs && g_d3d11.ps &&
		g_d3d11.layout && g_d3d11.vb && g_d3d11.sampler && g_d3d11.blend &&
		g_d3d11.rasterizer && g_d3d11.depth)
		return true;

	if (g_d3d11.device != device)
		release_d3d11_state();
	else
		release_d3d11_state();

	D3D11State state{};
	state.device = device;

	ID3DBlob *vs_blob = nullptr;
	ID3DBlob *ps_blob = nullptr;
	if (!compile_shader(kVsSrc, "main", "vs_4_0", &vs_blob) ||
		!compile_shader(kPsSrc, "main", "ps_4_0", &ps_blob)) {
		if (vs_blob)
			vs_blob->Release();
		if (ps_blob)
			ps_blob->Release();
		return false;
	}

	HRESULT hr = device->CreateVertexShader(vs_blob->GetBufferPointer(),
											vs_blob->GetBufferSize(), nullptr,
											&state.vs);
	if (SUCCEEDED(hr)) {
		hr = device->CreatePixelShader(ps_blob->GetBufferPointer(),
									   ps_blob->GetBufferSize(), nullptr,
									   &state.ps);
	}

	D3D11_INPUT_ELEMENT_DESC layout[] = {
		{"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0,
		 D3D11_INPUT_PER_VERTEX_DATA, 0},
		{"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16,
		 D3D11_INPUT_PER_VERTEX_DATA, 0},
	};
	if (SUCCEEDED(hr)) {
		hr = device->CreateInputLayout(layout, 2, vs_blob->GetBufferPointer(),
									   vs_blob->GetBufferSize(),
									   &state.layout);
	}
	vs_blob->Release();
	ps_blob->Release();

	if (SUCCEEDED(hr)) {
		D3D11_BUFFER_DESC bd{};
		bd.Usage = D3D11_USAGE_DYNAMIC;
		bd.ByteWidth = sizeof(Vertex) * 6;
		bd.BindFlags = D3D11_BIND_VERTEX_BUFFER;
		bd.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		hr = device->CreateBuffer(&bd, nullptr, &state.vb);
	}

	if (SUCCEEDED(hr)) {
		D3D11_SAMPLER_DESC sd{};
		sd.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
		sd.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
		sd.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
		sd.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
		sd.MaxLOD = D3D11_FLOAT32_MAX;
		hr = device->CreateSamplerState(&sd, &state.sampler);
	}

	if (SUCCEEDED(hr)) {
		D3D11_BLEND_DESC blend{};
		blend.RenderTarget[0].BlendEnable = TRUE;
		blend.RenderTarget[0].SrcBlend = D3D11_BLEND_ONE;
		blend.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
		blend.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
		blend.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
		blend.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
		blend.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
		blend.RenderTarget[0].RenderTargetWriteMask =
			D3D11_COLOR_WRITE_ENABLE_ALL;
		hr = device->CreateBlendState(&blend, &state.blend);
	}

	if (SUCCEEDED(hr)) {
		D3D11_RASTERIZER_DESC rs{};
		rs.FillMode = D3D11_FILL_SOLID;
		rs.CullMode = D3D11_CULL_NONE;
		rs.ScissorEnable = FALSE;
		rs.DepthClipEnable = TRUE;
		hr = device->CreateRasterizerState(&rs, &state.rasterizer);
	}

	if (SUCCEEDED(hr)) {
		D3D11_DEPTH_STENCIL_DESC ds{};
		ds.DepthEnable = FALSE;
		ds.StencilEnable = FALSE;
		hr = device->CreateDepthStencilState(&ds, &state.depth);
	}

	if (FAILED(hr)) {
		safe_release(state.depth);
		safe_release(state.rasterizer);
		safe_release(state.blend);
		safe_release(state.sampler);
		safe_release(state.vb);
		safe_release(state.layout);
		safe_release(state.ps);
		safe_release(state.vs);
		return false;
	}

	g_d3d11 = state;
	return true;
}

void OverlayRenderer::render_d3d11(ID3D11Device *device,
								   ID3D11DeviceContext *context,
								   IDXGISwapChain *swap_chain, unsigned width,
								   unsigned height) {
	if (!device || !context || !swap_chain || width == 0 || height == 0)
		return;
	if (g_d3d11.device && g_d3d11.device != device)
		release_d3d11_state();
	if (!initialize_d3d11(device))
		return;

	FrameSnapshot frame;
	if (!copy_snapshot(frame))
		return;
	const ipc::ShmOverlayHeader &header = frame.header;

	// upload only when sequence changes
	if (header.sequence != g_d3d11_sequence) {
		bool all_ok = true;
		for (std::size_t i = 0; i < ipc::kMaxPanels; i++) {
			if (i >= header.panel_count) {
				release_panel_texture(i);
				continue;
			}
			const ipc::ShmPanelHeader &panel = header.panels[i];
			if (!panel.visible || panel.width == 0 || panel.height == 0 ||
				panel.stride == 0) {
				release_panel_texture(i);
				continue;
			}
			if (g_d3d11.uploaded_sequence[i] == header.sequence &&
				g_d3d11.textures[i] && g_d3d11.tex_w[i] == panel.width &&
				g_d3d11.tex_h[i] == panel.height)
				continue;
			if (!ensure_panel_texture(device, i, panel.width, panel.height)) {
				all_ok = false;
				continue;
			}
			const std::uint8_t *pixels = frame.pixels[i].empty()
											 ? nullptr
											 : frame.pixels[i].data();
			if (!pixels) {
				all_ok = false;
				continue;
			}
			D3D11_MAPPED_SUBRESOURCE mapped{};
			if (FAILED(context->Map(g_d3d11.textures[i], 0,
									D3D11_MAP_WRITE_DISCARD, 0, &mapped))) {
				all_ok = false;
				continue;
			}
			for (unsigned row = 0; row < panel.height; row++) {
				std::memcpy(
					static_cast<std::uint8_t *>(mapped.pData) +
						row * mapped.RowPitch,
					pixels + row * panel.stride,
					std::min<std::uint32_t>(panel.stride, mapped.RowPitch));
			}
			context->Unmap(g_d3d11.textures[i], 0);
			g_d3d11.uploaded_sequence[i] = header.sequence;
		}
		if (all_ok)
			g_d3d11_sequence = header.sequence;
	}

	ID3D11RenderTargetView *rtv = nullptr;
	ID3D11Texture2D *backbuffer = nullptr;
	if (FAILED(swap_chain->GetBuffer(0, __uuidof(ID3D11Texture2D),
									 reinterpret_cast<void **>(&backbuffer))))
		return;
	if (FAILED(device->CreateRenderTargetView(backbuffer, nullptr, &rtv))) {
		backbuffer->Release();
		return;
	}
	backbuffer->Release();

	D3D11_VIEWPORT old_viewports
		[D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE]{};
	UINT viewport_count =
		D3D11_VIEWPORT_AND_SCISSORRECT_OBJECT_COUNT_PER_PIPELINE;
	context->RSGetViewports(&viewport_count, old_viewports);
	ID3D11RenderTargetView *old_rtvs[D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT] = {};
	ID3D11DepthStencilView *old_dsv = nullptr;
	context->OMGetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, old_rtvs,
								&old_dsv);
	ID3D11BlendState *old_blend = nullptr;
	FLOAT old_blend_factor[4] = {};
	UINT old_sample_mask = 0;
	context->OMGetBlendState(&old_blend, old_blend_factor, &old_sample_mask);
	ID3D11DepthStencilState *old_depth = nullptr;
	UINT old_stencil_ref = 0;
	context->OMGetDepthStencilState(&old_depth, &old_stencil_ref);
	ID3D11RasterizerState *old_rs = nullptr;
	context->RSGetState(&old_rs);
	ID3D11InputLayout *old_layout = nullptr;
	context->IAGetInputLayout(&old_layout);
	ID3D11Buffer *old_vb = nullptr;
	UINT old_stride = 0;
	UINT old_offset = 0;
	context->IAGetVertexBuffers(0, 1, &old_vb, &old_stride, &old_offset);
	D3D11_PRIMITIVE_TOPOLOGY old_topology = D3D11_PRIMITIVE_TOPOLOGY_UNDEFINED;
	context->IAGetPrimitiveTopology(&old_topology);
	ID3D11VertexShader *old_vs = nullptr;
	context->VSGetShader(&old_vs, nullptr, nullptr);
	ID3D11PixelShader *old_ps = nullptr;
	context->PSGetShader(&old_ps, nullptr, nullptr);
	ID3D11ShaderResourceView *old_srv = nullptr;
	context->PSGetShaderResources(0, 1, &old_srv);
	ID3D11SamplerState *old_sampler = nullptr;
	context->PSGetSamplers(0, 1, &old_sampler);

	context->OMSetRenderTargets(1, &rtv, nullptr);
	D3D11_VIEWPORT vp{};
	vp.Width = static_cast<float>(width);
	vp.Height = static_cast<float>(height);
	vp.MinDepth = 0.0f;
	vp.MaxDepth = 1.0f;
	context->RSSetViewports(1, &vp);
	FLOAT blend_factor[4] = {0, 0, 0, 0};
	context->OMSetBlendState(g_d3d11.blend, blend_factor, 0xffffffff);
	context->OMSetDepthStencilState(g_d3d11.depth, 0);
	context->RSSetState(g_d3d11.rasterizer);
	context->IASetInputLayout(g_d3d11.layout);
	UINT stride = sizeof(Vertex);
	UINT offset = 0;
	context->IASetVertexBuffers(0, 1, &g_d3d11.vb, &stride, &offset);
	context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
	context->VSSetShader(g_d3d11.vs, nullptr, 0);
	context->PSSetShader(g_d3d11.ps, nullptr, 0);
	context->PSSetSamplers(0, 1, &g_d3d11.sampler);

	for (std::size_t i = 0; i < ipc::kMaxPanels && i < header.panel_count;
		 i++) {
		const ipc::ShmPanelHeader &panel = header.panels[i];
		if (!panel.visible || !g_d3d11.srvs[i] || panel.width == 0 ||
			panel.height == 0)
			continue;

		const float left = -1.0f + 2.0f * (static_cast<float>(panel.left) /
										   static_cast<float>(width));
		const float right =
			-1.0f + 2.0f * (static_cast<float>(panel.left +
											   static_cast<int>(panel.width)) /
							static_cast<float>(width));
		const float top = 1.0f - 2.0f * (static_cast<float>(panel.top) /
										 static_cast<float>(height));
		const float bottom =
			1.0f - 2.0f * (static_cast<float>(panel.top +
											  static_cast<int>(panel.height)) /
						   static_cast<float>(height));

		Vertex verts[6] = {
			{left, top, 0, 1, 0, 0},	{right, top, 0, 1, 1, 0},
			{left, bottom, 0, 1, 0, 1}, {left, bottom, 0, 1, 0, 1},
			{right, top, 0, 1, 1, 0},	{right, bottom, 0, 1, 1, 1},
		};

		D3D11_MAPPED_SUBRESOURCE mapped{};
		if (SUCCEEDED(context->Map(g_d3d11.vb, 0, D3D11_MAP_WRITE_DISCARD, 0,
								   &mapped))) {
			std::memcpy(mapped.pData, verts, sizeof(verts));
			context->Unmap(g_d3d11.vb, 0);
		}
		context->PSSetShaderResources(0, 1, &g_d3d11.srvs[i]);
		context->Draw(6, 0);
	}

	context->RSSetViewports(viewport_count, old_viewports);
	context->OMSetRenderTargets(D3D11_SIMULTANEOUS_RENDER_TARGET_COUNT, old_rtvs,
								old_dsv);
	context->OMSetBlendState(old_blend, old_blend_factor, old_sample_mask);
	context->OMSetDepthStencilState(old_depth, old_stencil_ref);
	context->RSSetState(old_rs);
	context->IASetInputLayout(old_layout);
	context->IASetVertexBuffers(0, 1, &old_vb, &old_stride, &old_offset);
	context->IASetPrimitiveTopology(old_topology);
	context->VSSetShader(old_vs, nullptr, 0);
	context->PSSetShader(old_ps, nullptr, 0);
	context->PSSetShaderResources(0, 1, &old_srv);
	context->PSSetSamplers(0, 1, &old_sampler);

	if (old_sampler)
		old_sampler->Release();
	if (old_srv)
		old_srv->Release();
	if (old_ps)
		old_ps->Release();
	if (old_vs)
		old_vs->Release();
	if (old_vb)
		old_vb->Release();
	if (old_layout)
		old_layout->Release();
	if (old_rs)
		old_rs->Release();
	if (old_depth)
		old_depth->Release();
	if (old_blend)
		old_blend->Release();
	if (old_dsv)
		old_dsv->Release();
	for (auto *&rt : old_rtvs) {
		if (rt) {
			rt->Release();
			rt = nullptr;
		}
	}
	rtv->Release();
}

namespace {

struct D3D9PanelTexture {
	IDirect3DTexture9 *texture = nullptr;
	unsigned w = 0;
	unsigned h = 0;
	std::uint32_t uploaded_sequence = 0;
};

D3D9PanelTexture g_d3d9_textures[ipc::kMaxPanels];
std::uint32_t g_d3d9_sequence = 0;

void release_d3d9_texture(std::size_t i) {
	if (g_d3d9_textures[i].texture) {
		g_d3d9_textures[i].texture->Release();
		g_d3d9_textures[i] = {};
	}
	g_d3d9_textures[i].uploaded_sequence = 0;
}

void release_d3d9_textures() {
	for (std::size_t i = 0; i < ipc::kMaxPanels; i++)
		release_d3d9_texture(i);
}

struct D3D9TLVertex {
	float x, y, z, rhw;
	float u, v;
};
constexpr DWORD kD3D9FVF = D3DFVF_XYZRHW | D3DFVF_TEX1;

} // namespace

bool OverlayRenderer::initialize_d3d9(IDirect3DDevice9 *) { return true; }

void OverlayRenderer::on_d3d9_reset() {
	release_d3d9_textures();
	g_d3d9_sequence = 0;
}

void OverlayRenderer::on_d3d9_reset_success() { g_d3d9_sequence = 0; }

void OverlayRenderer::render_d3d9(IDirect3DDevice9 *device, unsigned width,
								  unsigned height) {
	if (!device || width == 0 || height == 0)
		return;

	FrameSnapshot frame;
	if (!copy_snapshot(frame))
		return;
	const ipc::ShmOverlayHeader &header = frame.header;

	if (header.sequence != g_d3d9_sequence) {
		bool all_ok = true;
		for (std::size_t i = 0; i < ipc::kMaxPanels; i++) {
			if (i >= header.panel_count) {
				release_d3d9_texture(i);
				continue;
			}
			const ipc::ShmPanelHeader &panel = header.panels[i];
			if (!panel.visible || panel.width == 0 || panel.height == 0) {
				release_d3d9_texture(i);
				continue;
			}
			const std::uint8_t *pixels = frame.pixels[i].empty()
											 ? nullptr
											 : frame.pixels[i].data();
			if (!pixels) {
				release_d3d9_texture(i);
				all_ok = false;
				continue;
			}
			if (g_d3d9_textures[i].uploaded_sequence == header.sequence &&
				g_d3d9_textures[i].texture && g_d3d9_textures[i].w == panel.width &&
				g_d3d9_textures[i].h == panel.height)
				continue;
			if (!g_d3d9_textures[i].texture ||
				g_d3d9_textures[i].w != panel.width ||
				g_d3d9_textures[i].h != panel.height) {
				release_d3d9_texture(i);
				if (FAILED(device->CreateTexture(
						panel.width, panel.height, 1, D3DUSAGE_DYNAMIC,
						D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT,
						&g_d3d9_textures[i].texture, nullptr))) {
					all_ok = false;
					continue;
				}
				g_d3d9_textures[i].w = panel.width;
				g_d3d9_textures[i].h = panel.height;
			}
			D3DLOCKED_RECT locked{};
			if (FAILED(g_d3d9_textures[i].texture->LockRect(
					0, &locked, nullptr, D3DLOCK_DISCARD))) {
				all_ok = false;
				continue;
			}
			for (unsigned row = 0; row < panel.height; row++) {
				std::memcpy(static_cast<std::uint8_t *>(locked.pBits) +
								row * locked.Pitch,
							pixels + row * panel.stride,
							std::min<std::uint32_t>(
								panel.stride,
								static_cast<std::uint32_t>(locked.Pitch)));
			}
			g_d3d9_textures[i].texture->UnlockRect(0);
			g_d3d9_textures[i].uploaded_sequence = header.sequence;
		}
		if (all_ok)
			g_d3d9_sequence = header.sequence;
	}

	IDirect3DStateBlock9 *state = nullptr;
	if (FAILED(device->CreateStateBlock(D3DSBT_ALL, &state)) || !state)
		return;
	if (FAILED(state->Capture())) {
		state->Release();
		return;
	}

	device->SetPixelShader(nullptr);
	device->SetVertexShader(nullptr);
	device->SetRenderState(D3DRS_ZENABLE, FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_ONE);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	device->SetRenderState(D3DRS_SEPARATEALPHABLENDENABLE, TRUE);
	device->SetRenderState(D3DRS_SRCBLENDALPHA, D3DBLEND_ONE);
	device->SetRenderState(D3DRS_DESTBLENDALPHA, D3DBLEND_INVSRCALPHA);
	device->SetRenderState(D3DRS_BLENDOPALPHA, D3DBLENDOP_ADD);
	device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
	device->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
	device->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
	device->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
	device->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
	device->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
	device->SetSamplerState(0, D3DSAMP_MINFILTER, D3DTEXF_LINEAR);
	device->SetSamplerState(0, D3DSAMP_MAGFILTER, D3DTEXF_LINEAR);
	device->SetFVF(kD3D9FVF);

	for (std::size_t i = 0; i < header.panel_count && i < ipc::kMaxPanels;
		 i++) {
		const ipc::ShmPanelHeader &panel = header.panels[i];
		if (!panel.visible || !g_d3d9_textures[i].texture || panel.width == 0 ||
			panel.height == 0)
			continue;
		const float x = static_cast<float>(panel.left) - 0.5f;
		const float y = static_cast<float>(panel.top) - 0.5f;
		const float w = static_cast<float>(panel.width);
		const float h = static_cast<float>(panel.height);
		D3D9TLVertex verts[6] = {
			{x, y, 0.f, 1.f, 0.f, 0.f},		{x + w, y, 0.f, 1.f, 1.f, 0.f},
			{x, y + h, 0.f, 1.f, 0.f, 1.f}, {x, y + h, 0.f, 1.f, 0.f, 1.f},
			{x + w, y, 0.f, 1.f, 1.f, 0.f}, {x + w, y + h, 0.f, 1.f, 1.f, 1.f},
		};
		device->SetTexture(0, g_d3d9_textures[i].texture);
		device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 2, verts,
								sizeof(D3D9TLVertex));
	}

	if (state) {
		state->Apply();
		state->Release();
	}
}

void OverlayRenderer::render_opengl(unsigned width, unsigned height) {
	if (width == 0 || height == 0)
		return;
	FrameSnapshot frame;
	if (!copy_snapshot(frame))
		return;
	const ipc::ShmOverlayHeader &header = frame.header;

	GLint prev_tex = 0;
	glGetIntegerv(GL_TEXTURE_BINDING_2D, &prev_tex);
	GLint prev_unpack_alignment = 4;
	GLint prev_unpack_row_length = 0;
	GLint prev_unpack_skip_pixels = 0;
	GLint prev_unpack_skip_rows = 0;
	glGetIntegerv(GL_UNPACK_ALIGNMENT, &prev_unpack_alignment);
	glGetIntegerv(GL_UNPACK_ROW_LENGTH, &prev_unpack_row_length);
	glGetIntegerv(GL_UNPACK_SKIP_PIXELS, &prev_unpack_skip_pixels);
	glGetIntegerv(GL_UNPACK_SKIP_ROWS, &prev_unpack_skip_rows);

	const bool changed = header.sequence != g_gl_sequence;
	if (changed) {
		bool all_ok = true;
		for (std::size_t i = 0; i < ipc::kMaxPanels; i++) {
			if (i >= header.panel_count) {
				release_gl_texture(i);
				continue;
			}
			const ipc::ShmPanelHeader &panel = header.panels[i];
			if (!panel.visible || panel.width == 0 || panel.height == 0) {
				release_gl_texture(i);
				continue;
			}
			const std::uint8_t *pixels = frame.pixels[i].empty()
											 ? nullptr
											 : frame.pixels[i].data();
			if (!pixels) {
				release_gl_texture(i);
				all_ok = false;
				continue;
			}
			if (g_gl_textures[i].id == 0)
				glGenTextures(1, &g_gl_textures[i].id);
			glBindTexture(GL_TEXTURE_2D, g_gl_textures[i].id);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
			glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
			glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
			glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
			glPixelStorei(GL_UNPACK_SKIP_PIXELS, 0);
			glPixelStorei(GL_UNPACK_SKIP_ROWS, 0);
			if (g_gl_textures[i].w != panel.width ||
				g_gl_textures[i].h != panel.height) {
				glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, panel.width,
							 panel.height, 0, GL_BGRA, GL_UNSIGNED_BYTE,
							 pixels);
				g_gl_textures[i].w = panel.width;
				g_gl_textures[i].h = panel.height;
			} else {
				glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, panel.width,
								panel.height, GL_BGRA, GL_UNSIGNED_BYTE,
								pixels);
			}
			g_gl_textures[i].uploaded_sequence = header.sequence;
		}
		if (all_ok)
			g_gl_sequence = header.sequence;
	}

	glPushAttrib(GL_ALL_ATTRIB_BITS);
	glPushClientAttrib(GL_CLIENT_PIXEL_STORE_BIT);
	glMatrixMode(GL_PROJECTION);
	glPushMatrix();
	glLoadIdentity();
	glOrtho(0, width, height, 0, -1, 1);
	glMatrixMode(GL_MODELVIEW);
	glPushMatrix();
	glLoadIdentity();

	glDisable(GL_DEPTH_TEST);
	glDisable(GL_CULL_FACE);
	glDisable(GL_LIGHTING);
	glEnable(GL_BLEND);
	glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
	glEnable(GL_TEXTURE_2D);
	glColor4f(1.f, 1.f, 1.f, 1.f);

	for (std::size_t i = 0; i < header.panel_count && i < ipc::kMaxPanels;
		 i++) {
		const ipc::ShmPanelHeader &panel = header.panels[i];
		if (!panel.visible || g_gl_textures[i].id == 0 || panel.width == 0 ||
			panel.height == 0 ||
			g_gl_textures[i].uploaded_sequence != header.sequence)
			continue;
		glBindTexture(GL_TEXTURE_2D, g_gl_textures[i].id);
		const float x = static_cast<float>(panel.left);
		const float y = static_cast<float>(panel.top);
		const float w = static_cast<float>(panel.width);
		const float h = static_cast<float>(panel.height);
		glBegin(GL_TRIANGLE_STRIP);
		glTexCoord2f(0.f, 0.f);
		glVertex2f(x, y);
		glTexCoord2f(1.f, 0.f);
		glVertex2f(x + w, y);
		glTexCoord2f(0.f, 1.f);
		glVertex2f(x, y + h);
		glTexCoord2f(1.f, 1.f);
		glVertex2f(x + w, y + h);
		glEnd();
	}

	glMatrixMode(GL_MODELVIEW);
	glPopMatrix();
	glMatrixMode(GL_PROJECTION);
	glPopMatrix();
	glPopClientAttrib();
	glPopAttrib();

	glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(prev_tex));
	glPixelStorei(GL_UNPACK_ALIGNMENT, prev_unpack_alignment);
	glPixelStorei(GL_UNPACK_ROW_LENGTH, prev_unpack_row_length);
	glPixelStorei(GL_UNPACK_SKIP_PIXELS, prev_unpack_skip_pixels);
	glPixelStorei(GL_UNPACK_SKIP_ROWS, prev_unpack_skip_rows);
}

} // namespace mangosu::hook

#endif
