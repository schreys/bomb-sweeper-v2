// Tunnel Rescue for Xbox (Microsoft GDK): window, game loop, keyboard and Gaming Runtime start-up.
#include "Audio.h"
#include "Draw.h"
#include "Game.h"
#include "Input.h"
#include "Renderer.h"

#include <Windows.h>
#include <objbase.h>
#include <XGameRuntime.h>

#include <algorithm>
#include <string>
#include <vector>

namespace
{
	Renderer GRenderer;
	Game GGame;
	std::vector<Action> GActions;
	bool GFullscreen = false;
	RECT GWindowedRect = {};

	void SetFullscreen(HWND Window, bool Fullscreen)
	{
		if (Fullscreen == GFullscreen) return;
		GFullscreen = Fullscreen;
		if (Fullscreen)
		{
			// Borderless window covering the monitor.
			GetWindowRect(Window, &GWindowedRect);
			MONITORINFO Monitor = {sizeof(Monitor)};
			GetMonitorInfoW(MonitorFromWindow(Window, MONITOR_DEFAULTTONEAREST), &Monitor);
			SetWindowLongPtrW(Window, GWL_STYLE, WS_POPUP | WS_VISIBLE);
			const RECT& M = Monitor.rcMonitor;
			SetWindowPos(Window, HWND_TOP, M.left, M.top, M.right - M.left, M.bottom - M.top, SWP_FRAMECHANGED);
		}
		else
		{
			SetWindowLongPtrW(Window, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
			const RECT& W = GWindowedRect;
			SetWindowPos(Window, nullptr, W.left, W.top, W.right - W.left, W.bottom - W.top, SWP_FRAMECHANGED | SWP_NOZORDER);
		}
	}

	bool KeyAction(WPARAM Key, Action& Out)
	{
		switch (Key)
		{
		case VK_UP: case 'W': case 'Z': Out = Action::Up; return true; // ZQSD for AZERTY, WASD for QWERTY
		case VK_DOWN: case 'S': Out = Action::Down; return true;
		case VK_LEFT: case 'A': case 'Q': Out = Action::Left; return true;
		case VK_RIGHT: case 'D': Out = Action::Right; return true;
		case VK_RETURN: case VK_SPACE: Out = Action::Confirm; return true;
		case 'R': Out = Action::Boom; return true;
		case 'P': Out = Action::Pause; return true;
		case 'F': Out = Action::Fullscreen; return true;
		case 'M': Out = Action::Mute; return true;
		case VK_ESCAPE: Out = Action::Back; return true;
		default: return false;
		}
	}

	LRESULT CALLBACK WindowProc(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam)
	{
		switch (Message)
		{
		case WM_KEYDOWN:
		{
			Action A;
			const bool Repeat = (LParam & (1 << 30)) != 0;
			if (!Repeat && KeyAction(WParam, A)) GActions.push_back(A);
			return 0;
		}
		case WM_SYSKEYDOWN:
			if (WParam == VK_RETURN) GActions.push_back(Action::Fullscreen); // Alt+Enter
			break;
		case WM_SIZE:
			if (WParam != SIZE_MINIMIZED) GRenderer.Resize(LOWORD(LParam), HIWORD(LParam));
			return 0;
		case WM_ACTIVATEAPP:
			// Pause when the player switches to another application.
			if (!WParam) GGame.PauseIfPlaying();
			return 0;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		}
		return DefWindowProcW(Window, Message, WParam, LParam);
	}

	std::string PlatformText(HRESULT RuntimeResult)
	{
		if (FAILED(RuntimeResult))
		{
			char Buffer[48];
			sprintf_s(Buffer, "GDK UIT (%08X)", static_cast<unsigned>(RuntimeResult));
			return Buffer;
		}
		const XSystemAnalyticsInfo Info = XSystemGetAnalyticsInfo();
		return std::string("GDK ACTIEF - ") + Info.family;
	}
}

int WINAPI wWinMain(HINSTANCE Instance, HINSTANCE, PWSTR CommandLine, int)
{
	SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
	CoInitializeEx(nullptr, COINIT_MULTITHREADED); // XAudio2 needs COM
	const HRESULT RuntimeResult = XGameRuntimeInitialize();

	WNDCLASSEXW Class = {sizeof(Class)};
	Class.style = CS_HREDRAW | CS_VREDRAW;
	Class.lpfnWndProc = WindowProc;
	Class.hInstance = Instance;
	Class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
	Class.hIcon = LoadIconW(Instance, L"IDI_ICON");
	Class.lpszClassName = L"TunnelRescue";
	RegisterClassExW(&Class);

	RECT Rect = {0, 0, 1280, 720};
	AdjustWindowRect(&Rect, WS_OVERLAPPEDWINDOW, FALSE);
	HWND Window = CreateWindowExW(0, Class.lpszClassName, L"Tunnel Rescue", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
		Rect.right - Rect.left, Rect.bottom - Rect.top, nullptr, nullptr, Instance, nullptr);
	RECT Client;
	GetClientRect(Window, &Client);
	if (!GRenderer.Init(Window, Client.right, Client.bottom))
	{
		MessageBoxW(Window, L"Direct3D 12 kon niet starten.", L"Tunnel Rescue", MB_ICONERROR);
		return 1;
	}
	ShowWindow(Window, SW_SHOW);

	Input Controller;
	Controller.Init();
	Audio Sound;
	Sound.Init();
	GGame.Start();
	// --level N starts straight in maze N, for testing.
	if (const wchar_t* Level = wcsstr(CommandLine, L"--level ")) GGame.StartAt(_wtoi(Level + 8) - 1);
	HudInfo Info;
	Info.Platform = PlatformText(RuntimeResult);

	LARGE_INTEGER Frequency, Last, Now;
	QueryPerformanceFrequency(&Frequency);
	QueryPerformanceCounter(&Last);
	float Time = 0;
	float FrameSeconds = 0;
	MSG Message = {};
	while (Message.message != WM_QUIT)
	{
		if (PeekMessageW(&Message, nullptr, 0, 0, PM_REMOVE))
		{
			TranslateMessage(&Message);
			DispatchMessageW(&Message);
			continue;
		}
		QueryPerformanceCounter(&Now);
		const float Dt = std::min(static_cast<float>(Now.QuadPart - Last.QuadPart) / Frequency.QuadPart, 0.1f);
		Last = Now;
		Time += Dt;
		FrameSeconds = FrameSeconds > 0 ? FrameSeconds + (Dt - FrameSeconds) * 0.05f : Dt;

		Controller.Poll(GActions);
		Info.Controller = Controller.Connected;
		// Pause when the controller is disconnected, as Xbox requires.
		if (Controller.Lost) GGame.PauseIfPlaying();
		for (const Action A : GActions)
		{
			if (A == Action::Fullscreen)
			{
				SetFullscreen(Window, !GFullscreen);
			}
			else if (A == Action::Mute)
			{
				Sound.Muted = !Sound.Muted;
			}
			else if (A == Action::Back && GFullscreen)
			{
				// Back first leaves full screen, and pauses.
				GGame.PauseIfPlaying();
				SetFullscreen(Window, false);
			}
			else
			{
				GGame.Handle(A);
			}
		}
		GActions.clear();
		if (GGame.WantsQuit)
		{
			GGame.WantsQuit = false;
			DestroyWindow(Window);
			continue;
		}
		GGame.Update(Dt);
		for (const Sfx S : GGame.Sounds) Sound.Play(S);
		GGame.Sounds.clear();
		Info.Muted = Sound.Muted;

		if (IsIconic(Window))
		{
			Sleep(16); // nothing to draw while minimized
			continue;
		}
		Info.Fps = FrameSeconds > 0 ? 1 / FrameSeconds : 0;
		GRenderer.BeginFrame();
		if (GGame.St == State::Title) DrawTitle(GRenderer, GGame, Info, Time);
		else DrawGame(GRenderer, GGame, Info, Time);
		GRenderer.EndFrame({0.02f, 0.02f, 0.025f});
	}

	GRenderer.Shutdown();
	Controller.Shutdown();
	Sound.Shutdown();
	if (SUCCEEDED(RuntimeResult)) XGameRuntimeUninitialize();
	CoUninitialize();
	return 0;
}
