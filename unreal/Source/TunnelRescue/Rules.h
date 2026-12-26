#pragma once

#include "CoreMinimal.h"

// Maze rules, identical to game/game.js. Edge keys are "h<row><col>" or "v<row><col>".
namespace Sweeper
{
	constexpr int32 Rows = 4;
	constexpr int32 Cols = 6;

	struct FLevel
	{
		int32 Id = 0;
		int32 Time = 25;
		FIntPoint Start = FIntPoint::ZeroValue; // X = row, Y = column
		TArray<FString> Walls;
		TArray<FString> Bombs;
		FString Solution;
	};

	enum class EMove { Moved, Pushed, Bumped, Defused };

	struct FMoveResult
	{
		EMove Type = EMove::Bumped;
		FString From; // pushed wall, or the bomb's edge when defused
		FString To;
	};

	struct FMaze
	{
		TSet<FString> Walls;
		TArray<FString> Bombs;
		FIntPoint Player = FIntPoint::ZeroValue;

		void Load(const FLevel& Level);
		// True when there is a wall in that direction which can slide one cell further.
		bool CanPush(TCHAR Dir, FString& From, FString& To) const;
		FMoveResult Move(TCHAR Dir);
	};

	FIntPoint Delta(TCHAR Dir);
	bool LoadLevels(TArray<FLevel>& Out);
}
