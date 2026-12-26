#include "Draw.h"
#include "Game.h"
#include "Renderer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

using namespace DirectX;

namespace
{
	// Industrial palette, matching the Unreal prototype.
	const Color Panel{0.008f, 0.008f, 0.01f, 0.92f};
	const Color Amber{0.95f, 0.5f, 0.02f};
	const Color Cream{0.85f, 0.78f, 0.62f};
	const Color Red{1.f, 0.12f, 0.06f};
	const Color Green{0.3f, 0.95f, 0.4f};
	const Color Concrete{0.2f, 0.2f, 0.21f};
	const Color Steel{0.3f, 0.31f, 0.33f};
	const Color Rust{0.85f, 0.42f, 0.08f};

	constexpr float WallHeight = 0.5f;
	constexpr float WallThickness = 0.14f;

	Color Mix(Color A, Color B, float T)
	{
		return {A.R + (B.R - A.R) * T, A.G + (B.G - A.G) * T, A.B + (B.B - A.B) * T, A.A + (B.A - A.A) * T};
	}

	Color Scale(Color C, float F)
	{
		return {C.R * F, C.G * F, C.B * F, C.A};
	}

	// A wall from (X0, Z0) to (X1, Z1) along one grid line, with a lighter cap so it reads well from the oblique camera.
	void WallBox(Renderer& R, float X0, float Z0, float X1, float Z1, Color C, float Height)
	{
		const float SX = std::max(X1 - X0, WallThickness);
		const float SZ = std::max(Z1 - Z0, WallThickness);
		const float X = (X0 + X1) / 2, Z = (Z0 + Z1) / 2;
		R.Box(X, Height / 2, Z, SX, Height, SZ, C);
		R.Box(X, Height + 0.015f, Z, SX, 0.03f, SZ, Scale(C, 1.25f));
	}

	std::string EdgeKey(char Kind, int Row, int Col)
	{
		return std::string(1, Kind) + std::to_string(Row) + std::to_string(Col);
	}

	enum class WallKind { None, Outer, Inner, Pushable };

	// Draws all resting walls. Walls in line with each other become one block, so nothing overlaps;
	// a wall only reaches into a corner when a crossing wall is there to meet it.
	void DrawWalls(Renderer& R, const Game& G, const std::set<std::string>& Pushable, const std::set<std::string>& Sliding, float Pulse)
	{
		const auto Kind = [&](const std::string& Key)
		{
			if (!G.Maze.Walls.contains(Key) || Sliding.contains(Key)) return WallKind::None;
			if (Sweeper::IsBoundary(Key)) return WallKind::Outer;
			return Pushable.contains(Key) ? WallKind::Pushable : WallKind::Inner;
		};
		const auto Has = [&](char K, int Row, int Col)
		{
			return Row >= 0 && Col >= 0 && G.Maze.Walls.contains(EdgeKey(K, Row, Col)) && !Sliding.contains(EdgeKey(K, Row, Col));
		};
		const Color Glow = Mix(Rust, Color{1.f, 0.85f, 0.2f}, Pulse * 0.6f);
		// Horizontal walls are a hair taller, so the tops of crossing walls never lie in the same plane.
		const auto Style = [&](WallKind K, bool Horizontal, Color& C, float& Height)
		{
			C = K == WallKind::Outer ? Steel : K == WallKind::Pushable ? Glow : Rust;
			Height = (K == WallKind::Outer ? WallHeight + 0.1f : WallHeight) + (Horizontal ? 0.006f : 0.f);
		};
		const float Half = WallThickness / 2;
		// How far a wall reaches past a corner where crossing walls meet it. Only one wall fills a corner:
		// horizontal walls run through, vertical ones stop against them. A wall that reaches into another
		// stops just inside it, so its end never lies in the same plane as the other wall's face.
		constexpr float Inset = 0.004f;
		const auto Reach = [&](WallKind K, bool Horizontal, bool MeetsInner, bool MeetsOuter)
		{
			if (K == WallKind::Outer) return MeetsOuter && Horizontal ? Half : 0.f;
			if (MeetsOuter) return Half - Inset;
			return MeetsInner && Horizontal ? Half - Inset : 0.f;
		};
		const auto IsOuter = [&](char K, int Row, int Col) { return Has(K, Row, Col) && Sweeper::IsBoundary(EdgeKey(K, Row, Col)); };
		const auto IsInner = [&](char K, int Row, int Col) { return Has(K, Row, Col) && !Sweeper::IsBoundary(EdgeKey(K, Row, Col)); };

		// Horizontal lines: rows 0..4, segments along the columns.
		for (int Row = 0; Row <= Sweeper::Rows; ++Row)
		{
			for (int Col = 0; Col < Sweeper::Cols;)
			{
				const WallKind K = Kind(EdgeKey('h', Row, Col));
				int End = Col + 1;
				while (End < Sweeper::Cols && Kind(EdgeKey('h', Row, End)) == K) ++End;
				if (K != WallKind::None)
				{
					// Reach into a corner only where no other wall continues the line.
					const bool StartFree = Kind(EdgeKey('h', Row, Col - 1)) == WallKind::None;
					const bool EndFree = End >= Sweeper::Cols || Kind(EdgeKey('h', Row, End)) == WallKind::None;
					Color C;
					float Height;
					Style(K, true, C, Height);
					const float Start = StartFree ? Reach(K, true, IsInner('v', Row - 1, Col) || IsInner('v', Row, Col), IsOuter('v', Row - 1, Col) || IsOuter('v', Row, Col)) : 0.f;
					const float Finish = EndFree ? Reach(K, true, IsInner('v', Row - 1, End) || IsInner('v', Row, End), IsOuter('v', Row - 1, End) || IsOuter('v', Row, End)) : 0.f;
					WallBox(R, Col - Start, Row - Half, End + Finish, Row + Half, C, Height);
				}
				Col = End;
			}
		}
		// Vertical lines: columns 0..6, segments along the rows.
		for (int Col = 0; Col <= Sweeper::Cols; ++Col)
		{
			for (int Row = 0; Row < Sweeper::Rows;)
			{
				const WallKind K = Kind(EdgeKey('v', Row, Col));
				int End = Row + 1;
				while (End < Sweeper::Rows && Kind(EdgeKey('v', End, Col)) == K) ++End;
				if (K != WallKind::None)
				{
					const bool StartFree = Kind(EdgeKey('v', Row - 1, Col)) == WallKind::None;
					const bool EndFree = End >= Sweeper::Rows || Kind(EdgeKey('v', End, Col)) == WallKind::None;
					Color C;
					float Height;
					Style(K, false, C, Height);
					const float Start = StartFree ? Reach(K, false, IsInner('h', Row, Col - 1) || IsInner('h', Row, Col), IsOuter('h', Row, Col - 1) || IsOuter('h', Row, Col)) : 0.f;
					const float Finish = EndFree ? Reach(K, false, IsInner('h', End, Col - 1) || IsInner('h', End, Col), IsOuter('h', End, Col - 1) || IsOuter('h', End, Col)) : 0.f;
					WallBox(R, Col - Half, Row - Start, Col + Half, End + Finish, C, Height);
				}
				Row = End;
			}
		}
	}

	void DrawWorld(Renderer& R, const Game& G, float Time, bool Drift = false)
	{
		// Fixed oblique camera looking into the tunnel; the board is 6 x 4 cells.
		// On the title screen it drifts slowly from side to side.
		float ShakeX = Drift ? std::sin(Time * 0.25f) * 1.1f : 0.f;
		float ShakeY = Drift ? std::sin(Time * 0.17f) * 0.4f + 0.4f : 0.f;
		// On the title screen the camera looks further into the tunnel, so the board sits below the logo.
		const float LookZ = Drift ? -2.4f : 0.f;
		if (G.Shake > 0)
		{
			ShakeX += std::sin(Time * 61.f) * G.Shake * 0.25f;
			ShakeY += std::cos(Time * 47.f) * G.Shake * 0.25f;
		}
		const XMVECTOR Eye = XMVectorSet(3.f + ShakeX, 7.4f + ShakeY, 9.2f, 0);
		const XMVECTOR Target = XMVectorSet(3.f + ShakeX * 0.5f, -0.2f, 2.25f + LookZ, 0);
		const float Aspect = static_cast<float>(R.Width) / std::max(R.Height, 1);
		// Wide screens keep the vertical view; narrow ones widen it so the board stays visible.
		const float Fov = XMConvertToRadians(Aspect >= 1.5f ? 38.f : 38.f * 1.5f / Aspect);
		R.SetCamera(XMMatrixLookAtRH(Eye, Target, XMVectorSet(0, 1, 0, 0)) * XMMatrixPerspectiveFovRH(Fov, Aspect, 0.1f, 100.f));

		// Tunnel floor, side walls and the rock beyond.
		R.Box(3, -0.15f, 2, 18, 0.2f, 14, Scale(Concrete, 0.6f));
		for (int I = -4; I <= 10; I += 2)
		{
			// Steel floor plates around the maze.
			R.Box(static_cast<float>(I), -0.045f, -1.6f, 1.9f, 0.02f, 1.2f, Scale(Steel, 0.55f));
			R.Box(static_cast<float>(I), -0.045f, 5.6f, 1.9f, 0.02f, 1.2f, Scale(Steel, 0.55f));
		}
		R.Box(3, 1.2f, -3.2f, 18, 2.8f, 0.6f, Scale(Concrete, 0.75f));
		for (int I = -4; I <= 10; I += 3)
		{
			R.Box(static_cast<float>(I), 1.2f, -2.85f, 0.35f, 2.8f, 0.2f, Scale(Steel, 0.8f)); // pillars
			R.Box(static_cast<float>(I), 2.4f, -2.7f, 0.5f, 0.12f, 0.12f, {1.f, 0.75f, 0.35f}, false); // lamps
		}
		R.Box(3, 0.3f, -2.5f, 18, 0.14f, 0.14f, Rust); // pipe along the back wall
		R.Box(3, 0.55f, -2.5f, 18, 0.1f, 0.1f, Scale(Steel, 0.9f));

		// Floor tiles of the maze.
		for (int Row = 0; Row < Sweeper::Rows; ++Row)
		{
			for (int Col = 0; Col < Sweeper::Cols; ++Col)
			{
				const Color Tile = (Row + Col) % 2 ? Color{0.24f, 0.25f, 0.27f} : Color{0.21f, 0.22f, 0.24f};
				R.Box(Col + 0.5f, -0.025f, Row + 0.5f, 0.96f, 0.05f, 0.96f, Tile);
			}
		}

		// Walls; pushable ones glow amber, the outer frame is dark steel.
		const bool bPlaying = G.St == State::Playing;
		std::string PushFrom[4], PushTo[4];
		const char Dirs[4] = {'U', 'D', 'L', 'R'};
		for (int I = 0; I < 4; ++I)
		{
			if (!bPlaying || !G.Maze.CanPush(Dirs[I], PushFrom[I], PushTo[I])) PushFrom[I].clear();
		}
		const float Pulse = 0.5f + 0.5f * std::sin(Time * 5.f);
		std::set<std::string> Pushable, Sliding;
		for (int I = 0; I < 4; ++I)
		{
			if (PushFrom[I].empty()) continue;
			Pushable.insert(PushFrom[I]);
			// Track on the floor showing where the wall will slide.
			const Vec3 P = Game::WallPos(PushFrom[I]);
			const Vec3 To = Game::WallPos(PushTo[I]);
			const bool Horizontal = PushFrom[I][0] == 'h';
			R.Box((P.X + To.X) / 2, 0.005f, (P.Z + To.Z) / 2, Horizontal ? 0.9f : std::fabs(To.X - P.X) + 0.06f, 0.01f,
				Horizontal ? std::fabs(To.Z - P.Z) + 0.06f : 0.9f, {1.f, 0.8f, 0.1f, 0.35f + 0.25f * Pulse}, false);
		}
		// Walls that are still sliding are drawn on their own, between their old and new place.
		for (const WallSlide& Slide : G.Slides)
		{
			Sliding.insert(Slide.To);
			const Vec3 From = Game::WallPos(Slide.From);
			const Vec3 To = Game::WallPos(Slide.To);
			const float T = 1 - (1 - Slide.T) * (1 - Slide.T);
			const float X = From.X + (To.X - From.X) * T, Z = From.Z + (To.Z - From.Z) * T;
			const float Half = WallThickness / 2;
			if (Slide.To[0] == 'h') WallBox(R, X - 0.5f, Z - Half, X + 0.5f, Z + Half, Rust, WallHeight);
			else WallBox(R, X - Half, Z - 0.5f, X + Half, Z + 0.5f, Rust, WallHeight);
		}
		DrawWalls(R, G, Pushable, Sliding, Pulse);

		// Bombs wait in openings of the outer wall; the light blinks faster as time runs out.
		const float TimeFraction = G.TimeLeft / std::max(1.f, static_cast<float>(G.CurrentLevel().Time));
		const float BlinkRate = 2.f + (1 - TimeFraction) * 10.f;
		const bool Blink = std::fmod(Time * BlinkRate, 1.f) < 0.5f;
		for (const std::string& Key : G.Maze.Bombs)
		{
			if (G.St == State::Exploded && G.StateTime > 0.05f) continue;
			const Vec3 P = Game::BombPos(Key);
			const bool Defused = Key == G.DefusedAt;
			R.Box(P.X, 0.04f, P.Z, 0.62f, 0.08f, 0.62f, Scale(Steel, 0.7f)); // plinth
			R.Box(P.X, 0.26f, P.Z, 0.42f, 0.36f, 0.42f, {0.08f, 0.08f, 0.09f});
			R.Box(P.X, 0.26f, P.Z, 0.46f, 0.08f, 0.46f, Amber); // hazard band
			const Color Light = Defused ? Green : (Blink || G.St != State::Playing ? Red : Color{0.25f, 0.03f, 0.02f});
			R.Box(P.X, 0.5f, P.Z, 0.12f, 0.1f, 0.12f, Light, false);
			if (!Defused && G.St == State::Playing)
			{
				// Fuse wire shortens with the clock.
				const float Fuse = 0.05f + 0.3f * TimeFraction;
				R.Box(P.X, 0.46f + Fuse / 2, P.Z + 0.1f, 0.03f, Fuse, 0.03f, Cream);
			}
		}

		// The player: suit, helmet with lamp, visor facing the camera.
		if (G.St != State::GameOver)
		{
			const Vec3 P = G.PlayerPos();
			const float Bob = G.WalkT < 1 ? std::sin(G.WalkT * 3.14159f) * 0.05f : 0.f;
			const float Y = P.Y + Bob;
			R.Box(P.X, Y + 0.02f, P.Z, 0.4f, 0.03f, 0.4f, {0, 0, 0, 0.35f}, false); // shadow
			R.Box(P.X, Y + 0.24f, P.Z, 0.34f, 0.38f, 0.28f, {0.12f, 0.32f, 0.7f});
			R.Box(P.X, Y + 0.46f, P.Z, 0.26f, 0.12f, 0.24f, {0.85f, 0.7f, 0.55f});
			R.Box(P.X, Y + 0.56f, P.Z, 0.34f, 0.12f, 0.32f, Amber);
			R.Box(P.X, Y + 0.46f, P.Z + 0.125f, 0.2f, 0.06f, 0.02f, {0.05f, 0.05f, 0.06f});
			R.Box(P.X, Y + 0.58f, P.Z + 0.17f, 0.08f, 0.05f, 0.03f, {1.f, 0.95f, 0.7f}, false);
		}

		for (const Particle& Part : G.Particles)
		{
			const float Fade = 1 - Part.Age / Part.Life;
			R.Box(Part.Pos.X, Part.Pos.Y, Part.Pos.Z, Part.Size, Part.Size, Part.Size, {Part.R, Part.G, Part.B, Fade}, false);
		}
	}

	void DrawStatus(Renderer& R, const HudInfo& Info)
	{
		char Buffer[32];
		std::snprintf(Buffer, sizeof(Buffer), "%s%.0f FPS", Info.Muted ? "GELUID UIT   " : "", Info.Fps);
		R.Text(R.HudWidth() - 24, 694, 2, (Info.Platform + "   " + Buffer).c_str(), Scale(Cream, 0.7f), Align::Right, false);
	}

	// A strip of hazard tape: alternating amber and black blocks.
	void Hazard(Renderer& R, float Y, float H, float Offset)
	{
		const float W = R.HudWidth();
		R.Rect(0, Y, W, H, {0.02f, 0.02f, 0.02f, 0.95f});
		for (float X = std::fmod(Offset, 2 * H) - 2 * H; X < W; X += 2 * H) R.Rect(X, Y, H, H, Amber);
	}

	void Banner(Renderer& R, const char* Title, const char* Line, Color TitleColor)
	{
		const float W = R.HudWidth();
		R.Rect(0, 280, W, 160, {0.005f, 0.005f, 0.006f, 0.85f});
		R.Rect(0, 280, W, 3, Amber);
		R.Rect(0, 437, W, 3, Amber);
		R.Text(W / 2, Line ? 305.f : 332.f, 8, Title, TitleColor, Align::Center);
		if (Line) R.Text(W / 2, 385, 3, Line, Cream, Align::Center);
	}

	void DrawHud(Renderer& R, const Game& G, const HudInfo& Info, float Time)
	{
		const float W = R.HudWidth();
		char Buffer[64];

		if (G.Flash > 0) R.Rect(0, 0, W, 720, {1.f, 0.6f, 0.2f, G.Flash * 0.6f});

		// Top bar: title, sector, time, score, lives.
		R.Rect(0, 0, W, 54, Panel);
		R.Rect(0, 52, W, 2, Scale(Amber, 0.7f));
		for (int I = 0; I < 3; ++I) R.Rect(20.f + I * 14, 14, 8, 26, Amber);
		R.Text(72, 17, 3, "TUNNEL RESCUE", Cream);
		std::snprintf(Buffer, sizeof(Buffer), "SECTOR %02d/%02zu", G.LevelIndex + 1, Sweeper::Levels().size());
		R.Rect(W / 2 - 120, 8, 240, 38, Amber);
		R.Text(W / 2, 17, 3, Buffer, Panel, Align::Center, false);

		const bool LowTime = G.TimeLeft < 5 && G.St == State::Playing;
		const bool Hide = LowTime && std::fmod(Time * 4.f, 1.f) < 0.3f;
		const int ShownTime = G.St == State::Defused ? G.TallyLeft : G.TicksLeft();
		R.Text(W - 470, 21, 2, "TIME", Cream);
		std::snprintf(Buffer, sizeof(Buffer), "%d", ShownTime);
		if (!Hide) R.Text(W - 360, 17, 3, Buffer, LowTime ? Red : Amber, Align::Right);
		R.Text(W - 330, 21, 2, "SCORE", Cream);
		std::snprintf(Buffer, sizeof(Buffer), "%d", G.Score);
		R.Text(W - 160, 17, 3, Buffer, Amber, Align::Right);
		for (int I = 0; I < 3; ++I)
		{
			const Color Helmet = I < G.Lives ? Amber : Color{0.12f, 0.1f, 0.08f};
			R.Rect(W - 130.f + I * 38, 18, 26, 14, Helmet);
			R.Rect(W - 134.f + I * 38, 30, 34, 5, Helmet);
		}

		// Bottom bar: controls for the controller (and keyboard), platform status.
		R.Rect(0, 680, W, 40, Panel);
		R.Rect(0, 680, W, 2, Scale(Amber, 0.7f));
		const char* Controls = Info.Controller
			? "D-PAD BEWEGEN   Y BOEM   MENU PAUZE   X GELUID   B STOP"
			: "PIJLTJES BEWEGEN   R BOEM   P PAUZE   M GELUID   ESC STOP";
		R.Text(24, 694, 2, Controls, Cream);
		DrawStatus(R, Info);

		switch (G.St)
		{
		case State::Title:
			Banner(R, "TUNNEL RESCUE", Info.Controller ? "DRUK OP A OM TE STARTEN" : "DRUK OP ENTER OM TE STARTEN", Amber);
			break;
		case State::Paused:
			Banner(R, "PAUZE", Info.Controller ? "MENU: VERDER   B: STOPPEN" : "P: VERDER   ESC: STOPPEN", Amber);
			break;
		case State::Defused:
			R.Rect(W / 2 - 200, 610, 400, 48, Amber);
			R.Text(W / 2, 624, 3, "BOM ONSCHADELIJK", Panel, Align::Center, false);
			break;
		case State::Exploded:
			if (G.StateTime > 0.3f) Banner(R, "BOEM!", G.Lives > 0 ? "NOG EEN POGING" : nullptr, Red);
			break;
		case State::GameOver:
			std::snprintf(Buffer, sizeof(Buffer), "SCORE %d - %s", G.Score, Info.Controller ? "A OM OPNIEUW TE BEGINNEN" : "ENTER OM OPNIEUW TE BEGINNEN");
			Banner(R, "GAME OVER", Buffer, Red);
			break;
		case State::Finished:
			std::snprintf(Buffer, sizeof(Buffer), "SCORE %d - %s", G.Score, Info.Controller ? "A OM OPNIEUW TE SPELEN" : "ENTER OM OPNIEUW TE SPELEN");
			Banner(R, "SECTOR VEILIG", Buffer, Green);
			break;
		case State::Playing:
			if (G.StateTime < 1.2f)
			{
				std::snprintf(Buffer, sizeof(Buffer), "SECTOR %02d", G.LevelIndex + 1);
				R.Text(W / 2, 600, 5, Buffer, {Cream.R, Cream.G, Cream.B, 1 - G.StateTime / 1.2f}, Align::Center);
			}
			break;
		}
	}
}

void DrawTitle(Renderer& R, const Game& G, const HudInfo& Info, float Time)
{
	DrawWorld(R, G, Time, true);
	const float W = R.HudWidth();
	R.Rect(0, 0, W, 720, {0, 0, 0, 0.3f});

	// Logo between two strips of hazard tape that slide in opposite directions.
	Hazard(R, 92, 14, Time * 40);
	R.Rect(0, 106, W, 226, {0.008f, 0.008f, 0.01f, 0.82f});
	Hazard(R, 332, 14, -Time * 40);
	R.Text(W / 2, 124, 13, "TUNNEL", Amber, Align::Center);
	R.Text(W / 2, 228, 13, "RESCUE", Cream, Align::Center);

	// PRESS START pulses.
	const float Pulse = 0.7f + 0.3f * std::sin(Time * 4.f);
	R.Text(W / 2, 520, 7, "PRESS START", {1.f, 0.85f, 0.4f, Pulse}, Align::Center);
	R.Text(W / 2, 590, 2.5f, Info.Controller ? "A  OF  MENU" : "ENTER", Scale(Cream, 0.85f), Align::Center);
	R.Text(24, 694, 2, Info.Controller ? "B STOPPEN   X GELUID" : "ESC STOPPEN   M GELUID", Scale(Cream, 0.8f));
	DrawStatus(R, Info);
}

void DrawGame(Renderer& R, const Game& G, const HudInfo& Info, float Time)
{
	DrawWorld(R, G, Time);
	DrawHud(R, G, Info, Time);
}
