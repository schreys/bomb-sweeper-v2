#include "Game.h"

#include <algorithm>
#include <cmath>
#include <random>

namespace
{
	// Same timing as game/game.js.
	constexpr int StartLives = 3;
	constexpr float Tick = 0.5f; // the clock ticks every half second
	constexpr float MoveTime = 0.12f;
	constexpr float PushTime = 0.16f;
	constexpr float BumpTime = 0.15f;
	constexpr float TallyDelay = 0.8f;
	constexpr float TallyRate = 0.085f;
	constexpr float ExplodedTime = 2.6f;
	constexpr float BackToTitleTime = 15.f;

	std::mt19937 Rng{12345};

	float Random(float Min, float Max)
	{
		return std::uniform_real_distribution<float>(Min, Max)(Rng);
	}

	Vec3 Lerp(Vec3 A, Vec3 B, float T)
	{
		return {A.X + (B.X - A.X) * T, A.Y + (B.Y - A.Y) * T, A.Z + (B.Z - A.Z) * T};
	}

	const float FireColors[][3] = {{1.f, 0.85f, 0.3f}, {1.f, 0.55f, 0.15f}, {1.f, 0.25f, 0.1f}, {1.f, 1.f, 1.f}};
	const float ConfettiColors[][3] = {{0.3f, 0.95f, 0.45f}, {1.f, 0.8f, 0.2f}, {0.35f, 0.7f, 1.f}, {1.f, 1.f, 1.f}};
}

void Game::Start()
{
	// The title screen shows the first maze behind the banner.
	LoadLevel(0);
	Sounds.clear();
	SetState(State::Title);
}

void Game::StartAt(int Level)
{
	NewGame();
	LoadLevel(std::clamp(Level, 0, static_cast<int>(Sweeper::Levels().size()) - 1));
}

void Game::NewGame()
{
	Score = 0;
	Lives = StartLives;
	LoadLevel(0);
}

void Game::LoadLevel(int Index)
{
	LevelIndex = Index;
	Maze.Load(CurrentLevel());
	TimeLeft = static_cast<float>(CurrentLevel().Time);
	DefusedAt.clear();
	Slides.clear();
	Particles.clear();
	WalkFrom = WalkTo = CellPos(Maze.Player);
	WalkT = 1;
	BumpT = 1;
	HurtDir = 0;
	Sounds.push_back(Sfx::LevelStart);
	SetState(State::Playing);
}

void Game::SetState(State S)
{
	St = S;
	StateTime = 0;
}

int Game::TicksLeft() const
{
	return std::max(0, static_cast<int>(std::ceil(TimeLeft / Tick - 1e-6f)));
}

Vec3 Game::CellPos(Sweeper::Cell C)
{
	return {C.Col + 0.5f, 0, C.Row + 0.5f};
}

Vec3 Game::BombPos(const std::string& Key)
{
	const int Row = Key[1] - '0';
	const int Col = Key[2] - '0';
	if (Key[0] == 'h') return {Col + 0.5f, 0, Row == 0 ? -0.5f : Sweeper::Rows + 0.5f};
	return {Col == 0 ? -0.5f : Sweeper::Cols + 0.5f, 0, Row + 0.5f};
}

Vec3 Game::WallPos(const std::string& Key)
{
	const int Row = Key[1] - '0';
	const int Col = Key[2] - '0';
	if (Key[0] == 'h') return {Col + 0.5f, 0, static_cast<float>(Row)};
	return {static_cast<float>(Col), 0, Row + 0.5f};
}

Vec3 Game::PlayerPos() const
{
	const float T = 1 - (1 - WalkT) * (1 - WalkT); // ease out
	Vec3 P = Lerp(WalkFrom, WalkTo, T);
	if (BumpT < 1)
	{
		const float Push = std::sin(BumpT * 3.14159f) * 0.12f;
		P.X += BumpDir.X * Push;
		P.Z += BumpDir.Z * Push;
	}
	if (HurtDir != 0)
	{
		// Blown away from the bomb in an arc.
		const float T2 = std::min(StateTime / 0.9f, 1.f);
		P.X += HurtDir * T2 * 0.8f;
		P.Y += std::sin(T2 * 3.14159f) * 0.9f;
	}
	return P;
}

void Game::PauseIfPlaying()
{
	if (St == State::Playing) SetState(State::Paused);
}

void Game::Handle(Action A)
{
	switch (A)
	{
	case Action::Up: Move('U'); break;
	case Action::Down: Move('D'); break;
	case Action::Left: Move('L'); break;
	case Action::Right: Move('R'); break;
	case Action::Confirm:
		if (St == State::Title || St == State::GameOver || St == State::Finished) NewGame();
		break;
	case Action::Boom:
		if (St == State::Playing) BlowUp();
		break;
	case Action::Pause:
		if (St == State::Playing) SetState(State::Paused);
		else if (St == State::Paused) SetState(State::Playing);
		break;
	case Action::Menu:
		// The controller's Menu button starts a game on a menu screen and pauses during play.
		Handle(St == State::Playing || St == State::Paused ? Action::Pause : Action::Confirm);
		break;
	case Action::Back:
		// Back pauses; pressing it again while paused (or on a menu screen) quits.
		if (St == State::Playing) SetState(State::Paused);
		else if (St == State::Paused || St == State::Title || St == State::GameOver || St == State::Finished) WantsQuit = true;
		break;
	case Action::Fullscreen:
	case Action::Mute:
		break; // handled by the window
	}
}

void Game::Walk(Vec3 To)
{
	WalkFrom = PlayerPos();
	WalkFrom.Y = 0;
	WalkTo = To;
	WalkT = 0;
	BumpT = 1;
}

void Game::Move(char Dir)
{
	if (St != State::Playing) return;
	const Sweeper::MoveResult Result = Maze.Move(Dir);
	switch (Result.Type)
	{
	case Sweeper::MoveType::Moved:
		Sounds.push_back(Sfx::Move);
		Walk(CellPos(Maze.Player));
		break;
	case Sweeper::MoveType::Pushed:
		Sounds.push_back(Sfx::Push);
		Walk(CellPos(Maze.Player));
		Slides.push_back({Result.From, Result.To, 0});
		break;
	case Sweeper::MoveType::Bumped:
	{
		const Sweeper::Cell D = Sweeper::Delta(Dir);
		BumpDir = {static_cast<float>(D.Col), 0, static_cast<float>(D.Row)};
		BumpT = 0;
		break;
	}
	case Sweeper::MoveType::Defused:
		Defuse(Result.From);
		break;
	}
}

void Game::Defuse(const std::string& Key)
{
	TallyLeft = TicksLeft();
	TallyWait = TallyDelay;
	DefusedAt = Key;
	Sounds.push_back(Sfx::LevelEnd);
	Walk(BombPos(Key));
	Vec3 At = BombPos(Key);
	At.Y = 0.5f;
	Burst(At, 60, 3.f, ConfettiColors, 4);
	SetState(State::Defused);
}

void Game::BlowUp()
{
	--Lives;
	Sounds.push_back(Sfx::Boom);
	Flash = 1;
	Shake = 0.35f;
	const Vec3 Player = PlayerPos();
	float Nearest = 1e9f;
	for (const std::string& Key : Maze.Bombs)
	{
		Vec3 At = BombPos(Key);
		const float Distance = std::hypot(At.X - Player.X, At.Z - Player.Z);
		if (Distance < Nearest)
		{
			Nearest = Distance;
			HurtDir = Player.X >= At.X ? 1.f : -1.f;
		}
		At.Y = 0.3f;
		Burst(At, 45, 4.5f, FireColors, 4);
	}
	if (HurtDir == 0) HurtDir = 1;
	SetState(State::Exploded);
}

void Game::Burst(Vec3 At, int Count, float Speed, const float (*Colors)[3], int ColorCount)
{
	for (int I = 0; I < Count; ++I)
	{
		Particle P;
		P.Pos = At;
		const float A = Random(0, 6.2832f);
		const float V = Speed * Random(0.3f, 1.f);
		P.Vel = {std::cos(A) * V, Random(1.5f, 1.f + Speed), std::sin(A) * V};
		P.Life = Random(0.6f, 1.3f);
		P.Size = Random(0.04f, 0.11f);
		P.R = Colors[I % ColorCount][0];
		P.G = Colors[I % ColorCount][1];
		P.B = Colors[I % ColorCount][2];
		Particles.push_back(P);
	}
}

void Game::Update(float Dt)
{
	StateTime += Dt;
	WalkT = std::min(WalkT + Dt / MoveTime, 1.f);
	BumpT = std::min(BumpT + Dt / BumpTime, 1.f);
	for (WallSlide& Slide : Slides) Slide.T = std::min(Slide.T + Dt / PushTime, 1.f);
	std::erase_if(Slides, [](const WallSlide& S) { return S.T >= 1; });
	for (Particle& P : Particles)
	{
		P.Age += Dt;
		P.Vel.Y -= 9.f * Dt;
		P.Pos.X += P.Vel.X * Dt;
		P.Pos.Y += P.Vel.Y * Dt;
		P.Pos.Z += P.Vel.Z * Dt;
		if (P.Pos.Y < P.Size)
		{
			P.Pos.Y = P.Size;
			P.Vel = {P.Vel.X * 0.5f, -P.Vel.Y * 0.35f, P.Vel.Z * 0.5f};
		}
	}
	std::erase_if(Particles, [](const Particle& P) { return P.Age >= P.Life; });
	Flash = std::max(Flash - Dt * 2.5f, 0.f);
	Shake = std::max(Shake - Dt, 0.f);

	switch (St)
	{
	case State::Playing:
	{
		const int Before = TicksLeft();
		TimeLeft -= Dt;
		if (TimeLeft > 0 && TicksLeft() < Before) Sounds.push_back(Sfx::Clock);
		if (TimeLeft <= 0)
		{
			TimeLeft = 0;
			BlowUp();
		}
		break;
	}
	case State::Defused:
		// The ticks left are counted into the score one by one.
		TallyWait -= Dt;
		while (TallyWait <= 0 && TallyLeft > 0)
		{
			--TallyLeft;
			++Score;
			Sounds.push_back(Sfx::Score);
			TimeLeft = TallyLeft * Tick;
			TallyWait += TallyLeft > 0 ? TallyRate : 0.6f;
		}
		if (TallyLeft == 0 && TallyWait <= 0)
		{
			const int Next = LevelIndex + 1;
			if (Next < static_cast<int>(Sweeper::Levels().size())) LoadLevel(Next);
			else
			{
				Sounds.push_back(Sfx::Victory);
				SetState(State::Finished);
			}
		}
		break;
	case State::Exploded:
		if (StateTime > ExplodedTime)
		{
			if (Lives > 0) LoadLevel(LevelIndex);
			else
			{
				Sounds.push_back(Sfx::GameOver);
				SetState(State::GameOver);
			}
		}
		break;
	case State::GameOver:
	case State::Finished:
		// Like an arcade cabinet, return to the title screen after a while.
		if (StateTime > BackToTitleTime) Start();
		break;
	default:
		break;
	}
}
