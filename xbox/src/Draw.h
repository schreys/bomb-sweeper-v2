#pragma once

#include <string>

class Game;
class Renderer;

struct HudInfo
{
	std::string Platform; // shown bottom right, e.g. "GDK ACTIEF - WINDOWS.DESKTOP"
	bool Controller = false;
	bool Muted = false;
	float Fps = 0;
};

// Draws the tunnel, the maze and the HUD for the current game state.
void DrawGame(Renderer& R, const Game& G, const HudInfo& Info, float Time);
// Title screen: the first maze in the background, the logo and PRESS START on top.
void DrawTitle(Renderer& R, const Game& G, const HudInfo& Info, float Time);
