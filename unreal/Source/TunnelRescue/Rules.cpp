#include "Rules.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace Sweeper
{
	static FString EdgeKey(FIntPoint Cell, FIntPoint D)
	{
		if (D.X == -1) return FString::Printf(TEXT("h%d%d"), Cell.X, Cell.Y);
		if (D.X == 1) return FString::Printf(TEXT("h%d%d"), Cell.X + 1, Cell.Y);
		if (D.Y == -1) return FString::Printf(TEXT("v%d%d"), Cell.X, Cell.Y);
		return FString::Printf(TEXT("v%d%d"), Cell.X, Cell.Y + 1);
	}

	static bool IsBoundary(const FString& Key)
	{
		return (Key[0] == 'h' && (Key[1] == '0' || Key[1] == '4')) ||
			(Key[0] == 'v' && (Key[2] == '0' || Key[2] == '6'));
	}

	FIntPoint Delta(TCHAR Dir)
	{
		switch (Dir)
		{
		case 'U': return FIntPoint(-1, 0);
		case 'D': return FIntPoint(1, 0);
		case 'L': return FIntPoint(0, -1);
		default: return FIntPoint(0, 1);
		}
	}

	void FMaze::Load(const FLevel& Level)
	{
		Walls = TSet<FString>(Level.Walls);
		Bombs = Level.Bombs;
		Player = Level.Start;
	}

	bool FMaze::CanPush(TCHAR Dir, FString& From, FString& To) const
	{
		const FIntPoint D = Delta(Dir);
		const FIntPoint Next = Player + D;
		if (Next.X < 0 || Next.X >= Rows || Next.Y < 0 || Next.Y >= Cols)
		{
			return false;
		}
		// A wall can only be pushed one cell further if nothing blocks it there.
		const FString Key = EdgeKey(Player, D);
		const FString Far = EdgeKey(Next, D);
		if (!Walls.Contains(Key) || IsBoundary(Key) || Walls.Contains(Far))
		{
			return false;
		}
		From = Key;
		To = Far;
		return true;
	}

	FMoveResult FMaze::Move(TCHAR Dir)
	{
		const FIntPoint D = Delta(Dir);
		const FIntPoint Next = Player + D;
		const FString Key = EdgeKey(Player, D);
		FMoveResult Result;
		if (Next.X < 0 || Next.X >= Rows || Next.Y < 0 || Next.Y >= Cols)
		{
			// Bombs lie outside the maze in an opening of the outer wall.
			if (!Walls.Contains(Key) && Bombs.Contains(Key))
			{
				Result.Type = EMove::Defused;
				Result.From = Key;
			}
			return Result;
		}
		if (Walls.Contains(Key))
		{
			if (!CanPush(Dir, Result.From, Result.To))
			{
				return Result;
			}
			Walls.Remove(Result.From);
			Walls.Add(Result.To);
			Result.Type = EMove::Pushed;
		}
		else
		{
			Result.Type = EMove::Moved;
		}
		Player = Next;
		return Result;
	}

	bool LoadLevels(TArray<FLevel>& Out)
	{
		Out.Reset();
		FString Text;
		TArray<TSharedPtr<FJsonValue>> Array;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("Data/levels.json"))) ||
			!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Array))
		{
			return false;
		}
		for (const TSharedPtr<FJsonValue>& Value : Array)
		{
			const TSharedPtr<FJsonObject> Object = Value->AsObject();
			FLevel Level;
			Level.Id = Object->GetIntegerField(TEXT("id"));
			Level.Time = Object->GetIntegerField(TEXT("time"));
			const TArray<TSharedPtr<FJsonValue>>& Start = Object->GetArrayField(TEXT("start"));
			Level.Start = FIntPoint(Start[0]->AsNumber(), Start[1]->AsNumber());
			Object->TryGetStringArrayField(TEXT("walls"), Level.Walls);
			Object->TryGetStringArrayField(TEXT("bombs"), Level.Bombs);
			Level.Solution = Object->GetStringField(TEXT("solution"));
			Out.Add(MoveTemp(Level));
		}
		return Out.Num() > 0;
	}
}
