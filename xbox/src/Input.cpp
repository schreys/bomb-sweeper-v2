#include "Input.h"

#include <Windows.h>
#include <GameInput.h>
#include <Xinput.h>

#include <cmath>

namespace
{
	// The left stick acts as a D-pad; these bits sit above GameInput's button bits.
	constexpr uint32_t StickUp = 1u << 20;
	constexpr uint32_t StickDown = 1u << 21;
	constexpr uint32_t StickLeft = 1u << 22;
	constexpr uint32_t StickRight = 1u << 23;
	constexpr float PressAt = 0.6f;
	constexpr float ReleaseAt = 0.35f;

	struct Mapping
	{
		uint32_t Bits;
		Action Result;
	};

	// A start, Y blow up, X sound on/off, Menu start/pause, View full screen, B back (pause, then quit).
	constexpr Mapping Mappings[] = {
		{GameInputGamepadDPadUp | StickUp, Action::Up},
		{GameInputGamepadDPadDown | StickDown, Action::Down},
		{GameInputGamepadDPadLeft | StickLeft, Action::Left},
		{GameInputGamepadDPadRight | StickRight, Action::Right},
		{GameInputGamepadA, Action::Confirm},
		{GameInputGamepadY, Action::Boom},
		{GameInputGamepadX, Action::Mute},
		{GameInputGamepadMenu, Action::Menu},
		{GameInputGamepadView, Action::Fullscreen},
		{GameInputGamepadB, Action::Back},
	};

	uint32_t FromXInput(WORD Buttons)
	{
		uint32_t Result = 0;
		if (Buttons & XINPUT_GAMEPAD_DPAD_UP) Result |= GameInputGamepadDPadUp;
		if (Buttons & XINPUT_GAMEPAD_DPAD_DOWN) Result |= GameInputGamepadDPadDown;
		if (Buttons & XINPUT_GAMEPAD_DPAD_LEFT) Result |= GameInputGamepadDPadLeft;
		if (Buttons & XINPUT_GAMEPAD_DPAD_RIGHT) Result |= GameInputGamepadDPadRight;
		if (Buttons & XINPUT_GAMEPAD_A) Result |= GameInputGamepadA;
		if (Buttons & XINPUT_GAMEPAD_B) Result |= GameInputGamepadB;
		if (Buttons & XINPUT_GAMEPAD_X) Result |= GameInputGamepadX;
		if (Buttons & XINPUT_GAMEPAD_Y) Result |= GameInputGamepadY;
		if (Buttons & XINPUT_GAMEPAD_START) Result |= GameInputGamepadMenu;
		if (Buttons & XINPUT_GAMEPAD_BACK) Result |= GameInputGamepadView;
		return Result;
	}
}

bool Input::Init()
{
	if (FAILED(GameInputCreate(&GameInput)))
	{
		GameInput = nullptr;
	}
	return GameInput != nullptr;
}

void Input::Shutdown()
{
	if (GameInput) GameInput->Release();
	GameInput = nullptr;
}

void Input::Poll(std::vector<Action>& Out)
{
	uint32_t Buttons = 0;
	float X = 0, Y = 0;
	bool Found = false;
	if (GameInput)
	{
		IGameInputReading* Reading = nullptr;
		if (SUCCEEDED(GameInput->GetCurrentReading(GameInputKindGamepad, nullptr, &Reading)))
		{
			GameInputGamepadState State = {};
			if (Reading->GetGamepadState(&State))
			{
				Buttons = State.buttons;
				X = State.leftThumbstickX;
				Y = State.leftThumbstickY;
				Found = true;
			}
			Reading->Release();
		}
	}
	else
	{
		for (DWORD Index = 0; Index < XUSER_MAX_COUNT && !Found; ++Index)
		{
			XINPUT_STATE State = {};
			if (XInputGetState(Index, &State) == ERROR_SUCCESS)
			{
				Buttons = FromXInput(State.Gamepad.wButtons);
				X = State.Gamepad.sThumbLX / 32767.f;
				Y = State.Gamepad.sThumbLY / 32767.f;
				Found = true;
			}
		}
	}

	Lost = Connected && !Found;
	Connected = Found;

	// The stick presses one direction at a time and must return near the centre before it repeats.
	if (Stick == 0)
	{
		if (std::fabs(X) > PressAt && std::fabs(X) >= std::fabs(Y)) Stick = X > 0 ? StickRight : StickLeft;
		else if (std::fabs(Y) > PressAt) Stick = Y > 0 ? StickUp : StickDown;
	}
	else if (std::fabs(X) < ReleaseAt && std::fabs(Y) < ReleaseAt)
	{
		Stick = 0;
	}
	Buttons |= Stick;

	const uint32_t Pressed = Buttons & ~Previous;
	Previous = Buttons;
	for (const Mapping& M : Mappings)
	{
		if (Pressed & M.Bits) Out.push_back(M.Result);
	}
}
