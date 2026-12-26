#include "Misc/AutomationTest.h"
#include "Rules.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSweeperSolutionsTest, "TunnelRescue.Solutions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FSweeperSolutionsTest::RunTest(const FString& Parameters)
{
	TArray<Sweeper::FLevel> Levels;
	if (!TestTrue(TEXT("levels load"), Sweeper::LoadLevels(Levels)))
	{
		return false;
	}
	for (const Sweeper::FLevel& Level : Levels)
	{
		Sweeper::FMaze Maze;
		Maze.Load(Level);
		Sweeper::EMove Last = Sweeper::EMove::Bumped;
		for (const TCHAR Dir : Level.Solution)
		{
			Last = Maze.Move(Dir).Type;
		}
		TestTrue(FString::Printf(TEXT("level %d is defused by its solution"), Level.Id), Last == Sweeper::EMove::Defused);
	}
	return true;
}

#endif
