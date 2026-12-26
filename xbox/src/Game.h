#pragma once

#include "Audio.h"
#include "Rules.h"

#include <string>
#include <vector>

enum class State { Title, Playing, Paused, Defused, Exploded, GameOver, Finished };

// What the player asked for, from the keyboard or a controller.
enum class Action { Up, Down, Left, Right, Confirm, Boom, Pause, Menu, Back, Fullscreen, Mute };

struct Vec3
{
	float X = 0, Y = 0, Z = 0;
};

struct Particle
{
	Vec3 Pos;
	Vec3 Vel;
	float Life = 1;
	float Age = 0;
	float Size = 0.1f;
	float R = 1, G = 1, B = 1;
};

struct WallSlide
{
	std::string From;
	std::string To;
	float T = 0;
};

class Game
{
public:
	void Start();
	// Starts a new game at the given level (0-based); used by --level for testing.
	void StartAt(int Level);
	void Update(float Dt);
	void Handle(Action A);
	void PauseIfPlaying();

	int TicksLeft() const;
	// World position of a cell centre or of a bomb in an opening of the outer wall (X = column, Z = row).
	static Vec3 CellPos(Sweeper::Cell C);
	static Vec3 BombPos(const std::string& Key);
	static Vec3 WallPos(const std::string& Key);
	Vec3 PlayerPos() const;
	const Sweeper::Level& CurrentLevel() const { return Sweeper::Levels()[LevelIndex]; }

	State St = State::Title;
	float StateTime = 0;
	Sweeper::Maze Maze;
	int LevelIndex = 0;
	float TimeLeft = 0;
	int Score = 0;
	int Lives = 0;
	bool WantsQuit = false;
	// Sounds raised since the last frame; the window plays and clears them.
	std::vector<Sfx> Sounds;

	// Animation state, read by the renderer.
	Vec3 WalkFrom;
	Vec3 WalkTo;
	float WalkT = 1;
	Vec3 BumpDir;
	float BumpT = 1;
	std::vector<WallSlide> Slides;
	std::vector<Particle> Particles;
	std::string DefusedAt;
	float HurtDir = 0;
	float Flash = 0;
	float Shake = 0;
	int TallyLeft = 0;

private:
	void NewGame();
	void LoadLevel(int Index);
	void SetState(State S);
	void Move(char Dir);
	void Walk(Vec3 To);
	void Defuse(const std::string& Key);
	void BlowUp();
	void Burst(Vec3 At, int Count, float Speed, const float (*Colors)[3], int ColorCount);

	float TallyWait = 0;
};
