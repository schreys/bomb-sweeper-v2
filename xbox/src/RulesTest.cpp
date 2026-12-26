// Plays the stored solution of every level; each one must end by defusing the bomb.
#include "Rules.h"

#include <cstdio>

int main()
{
	int Failed = 0;
	for (const Sweeper::Level& Level : Sweeper::Levels())
	{
		Sweeper::Maze Maze;
		Maze.Load(Level);
		Sweeper::MoveType Last = Sweeper::MoveType::Bumped;
		for (const char Dir : Level.Solution)
		{
			Last = Maze.Move(Dir).Type;
		}
		if (Last != Sweeper::MoveType::Defused)
		{
			std::printf("level %d: solution does not defuse the bomb\n", Level.Id);
			++Failed;
		}
	}
	std::printf("%zu levels, %d failed\n", Sweeper::Levels().size(), Failed);
	return Failed == 0 ? 0 : 1;
}
