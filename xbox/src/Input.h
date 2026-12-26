#pragma once

#include "Game.h"

#include <cstdint>
#include <vector>

struct IGameInput;

// Controller input through GameInput (the GDK input API, also used on console), with XInput as a fallback.
class Input
{
public:
	bool Init();
	void Shutdown();
	// Adds the actions of buttons pressed since the last call.
	void Poll(std::vector<Action>& Out);

	bool UsesGameInput() const { return GameInput != nullptr; }
	bool Connected = false;
	// True for one poll after the controller disappears, so the game can pause.
	bool Lost = false;

private:
	IGameInput* GameInput = nullptr;
	uint32_t Previous = 0;
	uint32_t Stick = 0;
};
