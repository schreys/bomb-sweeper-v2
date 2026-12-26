#pragma once

#include <d3d12.h>
#include <dxgi1_6.h>
#include <DirectXMath.h>
#include <wrl/client.h>

#include <cstdint>
#include <vector>

struct Color
{
	float R = 1, G = 1, B = 1, A = 1;
};

enum class Align { Left, Center, Right };

// Minimal Direct3D 12 renderer: every frame the game adds boxes (3D) and rectangles/text (HUD),
// which are drawn in two batches from a per-frame upload buffer.
class Renderer
{
public:
	bool Init(HWND Window, int Width, int Height);
	void Resize(int Width, int Height);
	void Shutdown();

	bool BeginFrame();
	void EndFrame(Color Clear);

	void SetCamera(DirectX::FXMMATRIX ViewProj);
	// Axis-aligned box around a centre; unlit boxes ignore the light (glow, particles).
	void Box(float X, float Y, float Z, float SizeX, float SizeY, float SizeZ, Color C, bool Lit = true);

	// HUD coordinates: the screen is 720 units high and HudWidth() units wide.
	float HudWidth() const { return Height > 0 ? 720.f * Width / Height : 1280.f; }
	void Rect(float X, float Y, float W, float H, Color C);
	// Pixel font, 7 units high per Size.
	void Text(float X, float Y, float Size, const char* Value, Color C, Align A = Align::Left, bool Shadow = true);
	static float TextWidth(const char* Value, float Size);

	int Width = 0;
	int Height = 0;

private:
	struct Vertex
	{
		float Position[3];
		float Normal[3];
		float Color[4];
	};

	static constexpr UINT FrameCount = 2;
	static constexpr UINT64 UploadSize = 16ull << 20;

	void CreateTargets();
	void WaitForFrame(UINT Index);
	void WaitForGpu();
	void Quad3D(const float (&P)[4][3], const float (&N)[3], Color C);

	template <class T> using ComPtr = Microsoft::WRL::ComPtr<T>;
	ComPtr<IDXGIFactory4> Factory;
	ComPtr<ID3D12Device> Device;
	ComPtr<ID3D12CommandQueue> Queue;
	ComPtr<IDXGISwapChain3> SwapChain;
	ComPtr<ID3D12DescriptorHeap> RtvHeap;
	ComPtr<ID3D12DescriptorHeap> DsvHeap;
	UINT RtvSize = 0;
	ComPtr<ID3D12Resource> BackBuffers[FrameCount];
	ComPtr<ID3D12Resource> DepthBuffer;
	ComPtr<ID3D12CommandAllocator> Allocators[FrameCount];
	ComPtr<ID3D12GraphicsCommandList> List;
	ComPtr<ID3D12Resource> UploadBuffers[FrameCount];
	uint8_t* Mapped[FrameCount] = {};
	ComPtr<ID3D12RootSignature> RootSignature;
	ComPtr<ID3D12PipelineState> WorldPipeline;
	ComPtr<ID3D12PipelineState> HudPipeline;
	ComPtr<ID3D12Fence> Fence;
	UINT64 FenceValues[FrameCount] = {};
	UINT64 NextFenceValue = 1;
	HANDLE FenceEvent = nullptr;
	UINT FrameIndex = 0;

	std::vector<Vertex> World;
	std::vector<Vertex> Hud;
	DirectX::XMFLOAT4X4 ViewProj{};
};
