#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Rules.h"
#include "Shapes.h"
#include "Board.generated.h"

class UCameraComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UTextRenderComponent;

enum class ESweeperState { Title, Playing, Paused, Defused, Exploded, GameOver, Finished };

// Surface looks; each is one material instance shared by all parts that use it.
enum class ELook : uint8
{
	Concrete, Post, Floor, Ground, Rock, Pipe, DarkSteel, Yellow, Blue, Suit, Black, Visor, Bomb, Hazard,
	LampGlow, TealGlow, TrackGlow, RedGlow, SparkGlow, GreenGlow, Count
};

USTRUCT()
struct FBoardBomb
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<USceneComponent> Root;
	UPROPERTY() TObjectPtr<USceneComponent> Body;
	UPROPERTY() TObjectPtr<UTextRenderComponent> Display;
	UPROPERTY() TObjectPtr<UPointLightComponent> Light;
	// Red burns while the bomb is armed, green once it is defused.
	UPROPERTY() TObjectPtr<UMeshComponent> RedLamp;
	UPROPERTY() TObjectPtr<UMeshComponent> GreenLamp;
	FString Edge;
};

USTRUCT()
struct FBoardParticle
{
	GENERATED_BODY()

	UPROPERTY() TObjectPtr<USceneComponent> Mesh;
	FVector Velocity = FVector::ZeroVector;
	float Age = 0.f;
	float Life = 1.f;
};

// The tunnel diorama: owns the game state and animates it.
UCLASS()
class ASweeperBoard : public AActor
{
	GENERATED_BODY()

public:
	ASweeperBoard();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	void Move(TCHAR Dir);
	void Confirm();
	void Restart();
	void TogglePause();

	ESweeperState State = ESweeperState::Title;
	int32 Score = 0;
	int32 Lives = 3;
	int32 LevelIndex = 0;
	int32 LevelCount() const { return Levels.Num(); }
	float TimeLeft = 0.f;
	// The clock counts half seconds; what is left when the bomb is defused is counted into the score.
	int32 TicksLeft() const;
	float StateTime = 0.f;
	float Flash = 0.f;

private:
	UPROPERTY() TObjectPtr<UCameraComponent> Camera;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Looks;
	UPROPERTY() TObjectPtr<USceneComponent> Player;
	UPROPERTY() TObjectPtr<USceneComponent> Torso;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Arms;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Legs;
	UPROPERTY() TMap<FString, TObjectPtr<USceneComponent>> Walls;
	// Yellow clamps and floor tracks marking the walls that can be pushed right now.
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Hints;
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Alcoves;
	UPROPERTY() TArray<FBoardBomb> Bombs;
	UPROPERTY() TArray<FBoardParticle> Particles;

	TArray<Sweeper::FLevel> Levels;
	Sweeper::FMaze Maze;

	int32 Tally = 0;
	float TallyWait = 0.f;
	float Clock = 0.f;
	float Shake = 0.f;

	FVector WalkFrom = FVector::ZeroVector;
	FVector WalkTo = FVector::ZeroVector;
	float WalkT = 1.f;
	FVector BumpDir = FVector::ZeroVector;
	float BumpT = 1.f;
	FString PushedWall;
	FVector PushFrom = FVector::ZeroVector;
	float PushT = 1.f;
	float PushPose = 0.f;
	bool bHintsDirty = false;

	void LoadLevel(int32 Index);
	void BlowUp();
	void SetState(ESweeperState NewState);
	void CreateLooks();
	void BuildLights();
	void BuildScenery();
	void BuildPlayer();
	USceneComponent* Group(USceneComponent* Parent, const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator);
	USceneComponent* Add(USceneComponent* Parent, const FShape& Shape, ELook Look, const FVector& Location,
		const FRotator& Rotation = FRotator::ZeroRotator, bool bShadow = true);
	USceneComponent* AddBox(USceneComponent* Parent, const FVector& Size, float Bevel, ELook Look,
		const FVector& Location, const FRotator& Rotation = FRotator::ZeroRotator);
	UPointLightComponent* AddLight(USceneComponent* Parent, const FVector& Location, const FLinearColor& Color,
		float Intensity, float Radius, bool bShadow = false);
	USceneComponent* MakeWall(const FString& Edge);
	USceneComponent* MakeAlcove(const FString& Edge);
	FBoardBomb MakeBomb(const FString& Edge);
	void RefreshHints();
	void Burst(const FVector& At, ELook Look, int32 Count, float Speed, float Size);
	void Animate(float DeltaSeconds);
	void PlaceCamera(const FVector& Offset);
};
