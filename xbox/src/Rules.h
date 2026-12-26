#pragma once

#include <set>
#include <string>
#include <vector>

// Maze rules, identical to game/game.js. Edge keys are "h<row><col>" (horizontal) or "v<row><col>" (vertical).
namespace Sweeper
{
	constexpr int Rows = 4;
	constexpr int Cols = 6;

	struct Cell
	{
		int Row = 0;
		int Col = 0;
	};

	struct Level
	{
		int Id = 0;
		int Time = 25;
		Cell Start;
		std::vector<std::string> Walls;
		std::vector<std::string> Bombs;
		std::string Solution;
	};

	enum class MoveType { Moved, Pushed, Bumped, Defused };

	struct MoveResult
	{
		MoveType Type = MoveType::Bumped;
		std::string From; // pushed wall, or the bomb's edge when defused
		std::string To;
	};

	struct Maze
	{
		std::set<std::string> Walls;
		std::vector<std::string> Bombs;
		Cell Player;

		void Load(const Level& Level);
		// True when there is a wall in that direction which can slide one cell further.
		bool CanPush(char Dir, std::string& From, std::string& To) const;
		MoveResult Move(char Dir);
	};

	Cell Delta(char Dir);
	bool IsBoundary(const std::string& Key);
	const std::vector<Level>& Levels();
}
