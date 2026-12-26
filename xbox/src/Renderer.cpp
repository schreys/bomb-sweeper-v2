#include "Renderer.h"
#include "Font.h"

#include "SceneVS.h"
#include "ScenePS.h"

#include <algorithm>
#include <cstring>

using namespace DirectX;

namespace
{
	constexpr DXGI_FORMAT BackBufferFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
	constexpr DXGI_FORMAT DepthFormat = DXGI_FORMAT_D32_FLOAT;

	struct RootConstants
	{
		XMFLOAT4X4 ViewProj;
		float Light[4];
	};

	D3D12_RESOURCE_BARRIER Transition(ID3D12Resource* Resource, D3D12_RESOURCE_STATES Before, D3D12_RESOURCE_STATES After)
	{
		D3D12_RESOURCE_BARRIER Barrier = {};
		Barrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
		Barrier.Transition.pResource = Resource;
		Barrier.Transition.StateBefore = Before;
		Barrier.Transition.StateAfter = After;
		Barrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
		return Barrier;
	}
}

bool Renderer::Init(HWND Window, int InWidth, int InHeight)
{
	Width = std::max(InWidth, 1);
	Height = std::max(InHeight, 1);

	UINT FactoryFlags = 0;
#ifdef _DEBUG
	ComPtr<ID3D12Debug> Debug;
	if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&Debug))))
	{
		Debug->EnableDebugLayer();
		FactoryFlags |= DXGI_CREATE_FACTORY_DEBUG;
	}
#endif
	if (FAILED(CreateDXGIFactory2(FactoryFlags, IID_PPV_ARGS(&Factory)))) return false;
	if (FAILED(D3D12CreateDevice(nullptr, D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&Device)))) return false;

	D3D12_COMMAND_QUEUE_DESC QueueDesc = {};
	QueueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
	if (FAILED(Device->CreateCommandQueue(&QueueDesc, IID_PPV_ARGS(&Queue)))) return false;

	DXGI_SWAP_CHAIN_DESC1 SwapDesc = {};
	SwapDesc.Width = Width;
	SwapDesc.Height = Height;
	SwapDesc.Format = BackBufferFormat;
	SwapDesc.SampleDesc.Count = 1;
	SwapDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	SwapDesc.BufferCount = FrameCount;
	SwapDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	ComPtr<IDXGISwapChain1> SwapChain1;
	if (FAILED(Factory->CreateSwapChainForHwnd(Queue.Get(), Window, &SwapDesc, nullptr, nullptr, &SwapChain1))) return false;
	Factory->MakeWindowAssociation(Window, DXGI_MWA_NO_ALT_ENTER); // the game handles full screen itself
	if (FAILED(SwapChain1.As(&SwapChain))) return false;

	D3D12_DESCRIPTOR_HEAP_DESC RtvDesc = {D3D12_DESCRIPTOR_HEAP_TYPE_RTV, FrameCount};
	D3D12_DESCRIPTOR_HEAP_DESC DsvDesc = {D3D12_DESCRIPTOR_HEAP_TYPE_DSV, 1};
	if (FAILED(Device->CreateDescriptorHeap(&RtvDesc, IID_PPV_ARGS(&RtvHeap)))) return false;
	if (FAILED(Device->CreateDescriptorHeap(&DsvDesc, IID_PPV_ARGS(&DsvHeap)))) return false;
	RtvSize = Device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
	CreateTargets();

	D3D12_HEAP_PROPERTIES UploadHeap = {D3D12_HEAP_TYPE_UPLOAD};
	D3D12_RESOURCE_DESC BufferDesc = {};
	BufferDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
	BufferDesc.Width = UploadSize;
	BufferDesc.Height = 1;
	BufferDesc.DepthOrArraySize = 1;
	BufferDesc.MipLevels = 1;
	BufferDesc.SampleDesc.Count = 1;
	BufferDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
	for (UINT I = 0; I < FrameCount; ++I)
	{
		if (FAILED(Device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&Allocators[I])))) return false;
		if (FAILED(Device->CreateCommittedResource(&UploadHeap, D3D12_HEAP_FLAG_NONE, &BufferDesc,
			D3D12_RESOURCE_STATE_GENERIC_READ, nullptr, IID_PPV_ARGS(&UploadBuffers[I])))) return false;
		D3D12_RANGE NoRead = {0, 0};
		UploadBuffers[I]->Map(0, &NoRead, reinterpret_cast<void**>(&Mapped[I]));
	}
	if (FAILED(Device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, Allocators[0].Get(), nullptr, IID_PPV_ARGS(&List)))) return false;
	List->Close();

	// Root signature: the camera and light as root constants.
	D3D12_ROOT_PARAMETER Parameter = {};
	Parameter.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
	Parameter.Constants.Num32BitValues = sizeof(RootConstants) / 4;
	Parameter.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	D3D12_ROOT_SIGNATURE_DESC RootDesc = {};
	RootDesc.NumParameters = 1;
	RootDesc.pParameters = &Parameter;
	RootDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT;
	ComPtr<ID3DBlob> Blob, Error;
	if (FAILED(D3D12SerializeRootSignature(&RootDesc, D3D_ROOT_SIGNATURE_VERSION_1, &Blob, &Error))) return false;
	if (FAILED(Device->CreateRootSignature(0, Blob->GetBufferPointer(), Blob->GetBufferSize(), IID_PPV_ARGS(&RootSignature)))) return false;

	const D3D12_INPUT_ELEMENT_DESC Layout[] = {
		{"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		{"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
		{"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0},
	};
	D3D12_GRAPHICS_PIPELINE_STATE_DESC Pso = {};
	Pso.pRootSignature = RootSignature.Get();
	Pso.VS = {g_SceneVS, sizeof(g_SceneVS)};
	Pso.PS = {g_ScenePS, sizeof(g_ScenePS)};
	Pso.InputLayout = {Layout, _countof(Layout)};
	Pso.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
	Pso.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	Pso.RasterizerState.DepthClipEnable = TRUE;
	D3D12_RENDER_TARGET_BLEND_DESC& Blend = Pso.BlendState.RenderTarget[0];
	Blend.BlendEnable = TRUE;
	Blend.SrcBlend = D3D12_BLEND_SRC_ALPHA;
	Blend.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
	Blend.BlendOp = D3D12_BLEND_OP_ADD;
	Blend.SrcBlendAlpha = D3D12_BLEND_ONE;
	Blend.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
	Blend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
	Blend.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
	Pso.DepthStencilState.DepthEnable = TRUE;
	Pso.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
	Pso.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
	Pso.SampleMask = UINT_MAX;
	Pso.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
	Pso.NumRenderTargets = 1;
	Pso.RTVFormats[0] = BackBufferFormat;
	Pso.DSVFormat = DepthFormat;
	Pso.SampleDesc.Count = 1;
	if (FAILED(Device->CreateGraphicsPipelineState(&Pso, IID_PPV_ARGS(&WorldPipeline)))) return false;
	Pso.DepthStencilState.DepthEnable = FALSE;
	Pso.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
	if (FAILED(Device->CreateGraphicsPipelineState(&Pso, IID_PPV_ARGS(&HudPipeline)))) return false;

	if (FAILED(Device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&Fence)))) return false;
	FenceEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
	return FenceEvent != nullptr;
}

void Renderer::CreateTargets()
{
	D3D12_CPU_DESCRIPTOR_HANDLE Rtv = RtvHeap->GetCPUDescriptorHandleForHeapStart();
	for (UINT I = 0; I < FrameCount; ++I)
	{
		SwapChain->GetBuffer(I, IID_PPV_ARGS(&BackBuffers[I]));
		Device->CreateRenderTargetView(BackBuffers[I].Get(), nullptr, Rtv);
		Rtv.ptr += RtvSize;
	}

	D3D12_HEAP_PROPERTIES DefaultHeap = {D3D12_HEAP_TYPE_DEFAULT};
	D3D12_RESOURCE_DESC DepthDesc = {};
	DepthDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	DepthDesc.Width = Width;
	DepthDesc.Height = Height;
	DepthDesc.DepthOrArraySize = 1;
	DepthDesc.MipLevels = 1;
	DepthDesc.Format = DepthFormat;
	DepthDesc.SampleDesc.Count = 1;
	DepthDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;
	D3D12_CLEAR_VALUE Clear = {};
	Clear.Format = DepthFormat;
	Clear.DepthStencil.Depth = 1.f;
	Device->CreateCommittedResource(&DefaultHeap, D3D12_HEAP_FLAG_NONE, &DepthDesc, D3D12_RESOURCE_STATE_DEPTH_WRITE, &Clear, IID_PPV_ARGS(&DepthBuffer));
	Device->CreateDepthStencilView(DepthBuffer.Get(), nullptr, DsvHeap->GetCPUDescriptorHandleForHeapStart());
}

void Renderer::WaitForFrame(UINT Index)
{
	if (Fence->GetCompletedValue() < FenceValues[Index])
	{
		Fence->SetEventOnCompletion(FenceValues[Index], FenceEvent);
		WaitForSingleObject(FenceEvent, INFINITE);
	}
}

void Renderer::WaitForGpu()
{
	if (!Queue) return;
	const UINT64 Value = NextFenceValue++;
	Queue->Signal(Fence.Get(), Value);
	Fence->SetEventOnCompletion(Value, FenceEvent);
	WaitForSingleObject(FenceEvent, INFINITE);
}

void Renderer::Resize(int InWidth, int InHeight)
{
	if (!SwapChain || InWidth <= 0 || InHeight <= 0 || (InWidth == Width && InHeight == Height)) return;
	WaitForGpu();
	for (ComPtr<ID3D12Resource>& Buffer : BackBuffers) Buffer.Reset();
	DepthBuffer.Reset();
	Width = InWidth;
	Height = InHeight;
	SwapChain->ResizeBuffers(FrameCount, Width, Height, DXGI_FORMAT_UNKNOWN, 0);
	CreateTargets();
}

void Renderer::Shutdown()
{
	WaitForGpu();
	if (FenceEvent) CloseHandle(FenceEvent);
	FenceEvent = nullptr;
}

bool Renderer::BeginFrame()
{
	FrameIndex = SwapChain->GetCurrentBackBufferIndex();
	WaitForFrame(FrameIndex);
	World.clear();
	Hud.clear();
	return true;
}

void Renderer::SetCamera(FXMMATRIX Matrix)
{
	XMStoreFloat4x4(&ViewProj, XMMatrixTranspose(Matrix));
}

void Renderer::EndFrame(Color Clear)
{
	// Copy both batches into this frame's upload buffer; anything beyond its size is dropped.
	const size_t MaxVertices = UploadSize / sizeof(Vertex);
	const size_t WorldCount = std::min(World.size(), MaxVertices);
	const size_t HudCount = std::min(Hud.size(), MaxVertices - WorldCount);
	std::memcpy(Mapped[FrameIndex], World.data(), WorldCount * sizeof(Vertex));
	std::memcpy(Mapped[FrameIndex] + WorldCount * sizeof(Vertex), Hud.data(), HudCount * sizeof(Vertex));

	Allocators[FrameIndex]->Reset();
	List->Reset(Allocators[FrameIndex].Get(), nullptr);
	ID3D12Resource* Target = BackBuffers[FrameIndex].Get();
	D3D12_RESOURCE_BARRIER ToTarget = Transition(Target, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
	List->ResourceBarrier(1, &ToTarget);

	D3D12_CPU_DESCRIPTOR_HANDLE Rtv = RtvHeap->GetCPUDescriptorHandleForHeapStart();
	Rtv.ptr += static_cast<SIZE_T>(FrameIndex) * RtvSize;
	const D3D12_CPU_DESCRIPTOR_HANDLE Dsv = DsvHeap->GetCPUDescriptorHandleForHeapStart();
	const float ClearColor[4] = {Clear.R, Clear.G, Clear.B, 1.f};
	List->ClearRenderTargetView(Rtv, ClearColor, 0, nullptr);
	List->ClearDepthStencilView(Dsv, D3D12_CLEAR_FLAG_DEPTH, 1.f, 0, 0, nullptr);
	List->OMSetRenderTargets(1, &Rtv, FALSE, &Dsv);
	const D3D12_VIEWPORT Viewport = {0, 0, static_cast<float>(Width), static_cast<float>(Height), 0, 1};
	const D3D12_RECT Scissor = {0, 0, Width, Height};
	List->RSSetViewports(1, &Viewport);
	List->RSSetScissorRects(1, &Scissor);
	List->SetGraphicsRootSignature(RootSignature.Get());
	List->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

	const D3D12_GPU_VIRTUAL_ADDRESS Base = UploadBuffers[FrameIndex]->GetGPUVirtualAddress();
	RootConstants Constants;
	if (WorldCount > 0)
	{
		Constants.ViewProj = ViewProj;
		XMStoreFloat4(reinterpret_cast<XMFLOAT4*>(Constants.Light), XMVector3Normalize(XMVectorSet(-0.45f, -1.f, -0.35f, 0)));
		Constants.Light[3] = 1;
		List->SetPipelineState(WorldPipeline.Get());
		List->SetGraphicsRoot32BitConstants(0, sizeof(Constants) / 4, &Constants, 0);
		const D3D12_VERTEX_BUFFER_VIEW View = {Base, static_cast<UINT>(WorldCount * sizeof(Vertex)), sizeof(Vertex)};
		List->IASetVertexBuffers(0, 1, &View);
		List->DrawInstanced(static_cast<UINT>(WorldCount), 1, 0, 0);
	}
	if (HudCount > 0)
	{
		XMStoreFloat4x4(&Constants.ViewProj, XMMatrixTranspose(XMMatrixOrthographicOffCenterLH(0, HudWidth(), 720, 0, 0, 1)));
		Constants.Light[3] = 0;
		List->SetPipelineState(HudPipeline.Get());
		List->SetGraphicsRoot32BitConstants(0, sizeof(Constants) / 4, &Constants, 0);
		const D3D12_VERTEX_BUFFER_VIEW View = {Base + WorldCount * sizeof(Vertex), static_cast<UINT>(HudCount * sizeof(Vertex)), sizeof(Vertex)};
		List->IASetVertexBuffers(0, 1, &View);
		List->DrawInstanced(static_cast<UINT>(HudCount), 1, 0, 0);
	}

	D3D12_RESOURCE_BARRIER ToPresent = Transition(Target, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
	List->ResourceBarrier(1, &ToPresent);
	List->Close();
	ID3D12CommandList* Lists[] = {List.Get()};
	Queue->ExecuteCommandLists(1, Lists);
	SwapChain->Present(1, 0);
	FenceValues[FrameIndex] = NextFenceValue++;
	Queue->Signal(Fence.Get(), FenceValues[FrameIndex]);
}

void Renderer::Quad3D(const float (&P)[4][3], const float (&N)[3], Color C)
{
	const int Order[6] = {0, 1, 2, 0, 2, 3};
	for (const int I : Order)
	{
		World.push_back({{P[I][0], P[I][1], P[I][2]}, {N[0], N[1], N[2]}, {C.R, C.G, C.B, C.A}});
	}
}

void Renderer::Box(float X, float Y, float Z, float SizeX, float SizeY, float SizeZ, Color C, bool Lit)
{
	const float X0 = X - SizeX / 2, X1 = X + SizeX / 2;
	const float Y0 = Y - SizeY / 2, Y1 = Y + SizeY / 2;
	const float Z0 = Z - SizeZ / 2, Z1 = Z + SizeZ / 2;
	const float L = Lit ? 1.f : 0.f;
	Quad3D({{X0, Y1, Z0}, {X1, Y1, Z0}, {X1, Y1, Z1}, {X0, Y1, Z1}}, {0, L, 0}, C);  // top
	Quad3D({{X0, Y0, Z0}, {X0, Y0, Z1}, {X1, Y0, Z1}, {X1, Y0, Z0}}, {0, -L, 0}, C); // bottom
	Quad3D({{X0, Y0, Z1}, {X0, Y1, Z1}, {X1, Y1, Z1}, {X1, Y0, Z1}}, {0, 0, L}, C);  // front (towards the camera)
	Quad3D({{X0, Y0, Z0}, {X1, Y0, Z0}, {X1, Y1, Z0}, {X0, Y1, Z0}}, {0, 0, -L}, C); // back
	Quad3D({{X0, Y0, Z0}, {X0, Y1, Z0}, {X0, Y1, Z1}, {X0, Y0, Z1}}, {-L, 0, 0}, C); // left
	Quad3D({{X1, Y0, Z0}, {X1, Y0, Z1}, {X1, Y1, Z1}, {X1, Y1, Z0}}, {L, 0, 0}, C);  // right
}

void Renderer::Rect(float X, float Y, float W, float H, Color C)
{
	const float P[6][2] = {{X, Y}, {X + W, Y}, {X + W, Y + H}, {X, Y}, {X + W, Y + H}, {X, Y + H}};
	for (const auto& V : P)
	{
		Hud.push_back({{V[0], V[1], 0}, {0, 0, 0}, {C.R, C.G, C.B, C.A}});
	}
}

float Renderer::TextWidth(const char* Value, float Size)
{
	const size_t Length = std::strlen(Value);
	return Length == 0 ? 0 : (Length * 6 - 1) * Size;
}

void Renderer::Text(float X, float Y, float Size, const char* Value, Color C, Align A, bool Shadow)
{
	if (A == Align::Center) X -= TextWidth(Value, Size) / 2;
	else if (A == Align::Right) X -= TextWidth(Value, Size);
	if (Shadow)
	{
		Text(X + Size * 0.6f, Y + Size * 0.6f, Size, Value, {0, 0, 0, C.A * 0.7f}, Align::Left, false);
	}
	for (const char* P = Value; *P; ++P, X += 6 * Size)
	{
		const Glyph* G = FindGlyph(*P);
		if (!G) continue;
		for (int Row = 0; Row < 7; ++Row)
		{
			// One rectangle per horizontal run of lit pixels.
			int Col = 0;
			while (Col < 5)
			{
				if (!(G->Rows[Row] & (0x10 >> Col)))
				{
					++Col;
					continue;
				}
				const int Start = Col;
				while (Col < 5 && (G->Rows[Row] & (0x10 >> Col))) ++Col;
				Rect(X + Start * Size, Y + Row * Size, (Col - Start) * Size, Size, C);
			}
		}
	}
}
