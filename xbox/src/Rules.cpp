#include "Rules.h"

#include <algorithm>

namespace Sweeper
{
	static std::string EdgeKey(Cell C, Cell D)
	{
		if (D.Row == -1) return "h" + std::to_string(C.Row) + std::to_string(C.Col);
		if (D.Row == 1) return "h" + std::to_string(C.Row + 1) + std::to_string(C.Col);
		if (D.Col == -1) return "v" + std::to_string(C.Row) + std::to_string(C.Col);
		return "v" + std::to_string(C.Row) + std::to_string(C.Col + 1);
	}

	static bool Inside(Cell C)
	{
		return C.Row >= 0 && C.Row < Rows && C.Col >= 0 && C.Col < Cols;
	}

	bool IsBoundary(const std::string& Key)
	{
		return (Key[0] == 'h' && (Key[1] == '0' || Key[1] == '4')) ||
			(Key[0] == 'v' && (Key[2] == '0' || Key[2] == '6'));
	}

	Cell Delta(char Dir)
	{
		switch (Dir)
		{
		case 'U': return {-1, 0};
		case 'D': return {1, 0};
		case 'L': return {0, -1};
		default: return {0, 1};
		}
	}

	void Maze::Load(const Level& Level)
	{
		Walls = std::set<std::string>(Level.Walls.begin(), Level.Walls.end());
		Bombs = Level.Bombs;
		Player = Level.Start;
	}

	bool Maze::CanPush(char Dir, std::string& From, std::string& To) const
	{
		const Cell D = Delta(Dir);
		const Cell Next{Player.Row + D.Row, Player.Col + D.Col};
		if (!Inside(Next))
		{
			return false;
		}
		// A wall can only be pushed one cell further if nothing blocks it there.
		const std::string Key = EdgeKey(Player, D);
		const std::string Far = EdgeKey(Next, D);
		if (!Walls.contains(Key) || IsBoundary(Key) || Walls.contains(Far))
		{
			return false;
		}
		From = Key;
		To = Far;
		return true;
	}

	MoveResult Maze::Move(char Dir)
	{
		const Cell D = Delta(Dir);
		const Cell Next{Player.Row + D.Row, Player.Col + D.Col};
		const std::string Key = EdgeKey(Player, D);
		MoveResult Result;
		if (!Inside(Next))
		{
			// Bombs lie outside the maze in an opening of the outer wall.
			if (!Walls.contains(Key) && std::find(Bombs.begin(), Bombs.end(), Key) != Bombs.end())
			{
				Result.Type = MoveType::Defused;
				Result.From = Key;
			}
			return Result;
		}
		if (Walls.contains(Key))
		{
			if (!CanPush(Dir, Result.From, Result.To))
			{
				return Result;
			}
			Walls.erase(Result.From);
			Walls.insert(Result.To);
			Result.Type = MoveType::Pushed;
		}
		else
		{
			Result.Type = MoveType::Moved;
		}
		Player = Next;
		return Result;
	}

	const std::vector<Level>& Levels()
	{
		static const std::vector<Level> All = {
#include "Levels.inc"
		};
		return All;
	}
}
