#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "Game.generated.h"

class ASweeperBoard;

UCLASS()
class ASweeperGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASweeperGameMode();
	virtual void BeginPlay() override;

	UPROPERTY() TObjectPtr<ASweeperBoard> Board;
};

UCLASS()
class ASweeperController : public APlayerController
{
	GENERATED_BODY()

public:
	virtual void SetupInputComponent() override;
	virtual void Tick(float DeltaSeconds) override;

private:
	ASweeperBoard* Board() const;
	void Up();
	void Down();
	void Left();
	void Right();
	void Confirm();
	void Restart();
	void Pause();
	void ToggleFullscreen();
	void Leave();
	void StartButton();
	void PauseIfPlaying();
	void SetFullscreen(bool bFullscreen);
	bool bWasForeground = false;
};

UCLASS()
class ASweeperHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void Text(const FString& Value, float X, float Y, int32 Size, const FLinearColor& Color, bool Centered = true);
	void Shape(const TArray<FVector2D>& Points, const FLinearColor& Color);
	void Box(float X, float Y, float W, float H, const FLinearColor& Color);
	void Frame(float X, float Y, float W, float H);
	void Slashes(float X, float Y, float H);
	void Helmet(float X, float Y, bool Alive);
	float FrameSeconds = 0.f;
};
