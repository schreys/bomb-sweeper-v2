#include "Game.h"
#include "Board.h"
#include "CanvasItem.h"
#include "Components/InputComponent.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

namespace
{
	// HUD coordinates are designed on a 1280 x 720 screen.
	constexpr float Width = 1280.f;
	constexpr float Height = 720.f;

	const FLinearColor Panel(0.008f, 0.008f, 0.009f, 0.94f);
	const FLinearColor Amber(0.95f, 0.5f, 0.015f);
	const FLinearColor Cream(0.85f, 0.78f, 0.62f);
	const FLinearColor Red(1.f, 0.08f, 0.04f);
}

ASweeperGameMode::ASweeperGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = ASweeperController::StaticClass();
	HUDClass = ASweeperHUD::StaticClass();
}

void ASweeperGameMode::BeginPlay()
{
	Super::BeginPlay();
	Board = GetWorld()->SpawnActor<ASweeperBoard>();
}

ASweeperBoard* ASweeperController::Board() const
{
	const ASweeperGameMode* Mode = GetWorld()->GetAuthGameMode<ASweeperGameMode>();
	return Mode ? Mode->Board : nullptr;
}

void ASweeperController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ASweeperBoard* Current = Board();
	if (Current && GetViewTarget() != Current)
	{
		SetViewTarget(Current);
	}
	// Pause when the player switches to another application.
	const UGameViewportClient* Client = GEngine->GameViewport;
	const bool bForeground = Client && Client->Viewport && Client->Viewport->IsForegroundWindow();
	if (bWasForeground && !bForeground)
	{
		PauseIfPlaying();
	}
	bWasForeground = bForeground;
}

void ASweeperController::SetupInputComponent()
{
	Super::SetupInputComponent();
	auto Bind = [this](const FKey& Key, void (ASweeperController::*Handler)())
	{
		InputComponent->BindKey(Key, IE_Pressed, this, Handler);
	};
	// ZQSD for AZERTY keyboards, WASD for QWERTY.
	for (const FKey& Key : {EKeys::Up, EKeys::W, EKeys::Z}) Bind(Key, &ASweeperController::Up);
	for (const FKey& Key : {EKeys::Down, EKeys::S}) Bind(Key, &ASweeperController::Down);
	for (const FKey& Key : {EKeys::Left, EKeys::A, EKeys::Q}) Bind(Key, &ASweeperController::Left);
	for (const FKey& Key : {EKeys::Right, EKeys::D}) Bind(Key, &ASweeperController::Right);
	Bind(EKeys::Enter, &ASweeperController::Confirm);
	Bind(EKeys::SpaceBar, &ASweeperController::Confirm);
	Bind(EKeys::R, &ASweeperController::Restart);
	Bind(EKeys::P, &ASweeperController::Pause);
	Bind(EKeys::F, &ASweeperController::ToggleFullscreen);
	Bind(EKeys::Escape, &ASweeperController::Leave);

	// Xbox controller: D-pad or left stick to move, A start, Y blow up, Menu pause, View full screen, B like Escape.
	for (const FKey& Key : {EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up}) Bind(Key, &ASweeperController::Up);
	for (const FKey& Key : {EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down}) Bind(Key, &ASweeperController::Down);
	for (const FKey& Key : {EKeys::Gamepad_DPad_Left, EKeys::Gamepad_LeftStick_Left}) Bind(Key, &ASweeperController::Left);
	for (const FKey& Key : {EKeys::Gamepad_DPad_Right, EKeys::Gamepad_LeftStick_Right}) Bind(Key, &ASweeperController::Right);
	Bind(EKeys::Gamepad_FaceButton_Bottom, &ASweeperController::Confirm);
	Bind(EKeys::Gamepad_FaceButton_Top, &ASweeperController::Restart);
	Bind(EKeys::Gamepad_Special_Right, &ASweeperController::StartButton);
	Bind(EKeys::Gamepad_Special_Left, &ASweeperController::ToggleFullscreen);
	Bind(EKeys::Gamepad_FaceButton_Right, &ASweeperController::Leave);
}

void ASweeperController::PauseIfPlaying()
{
	if (Board() && Board()->State == ESweeperState::Playing) Board()->TogglePause();
}

void ASweeperController::SetFullscreen(bool bFullscreen)
{
	UGameUserSettings* Settings = GEngine->GetGameUserSettings();
	Settings->SetFullscreenMode(bFullscreen ? EWindowMode::WindowedFullscreen : EWindowMode::Windowed);
	Settings->SetScreenResolution(bFullscreen ? Settings->GetDesktopResolution() : FIntPoint(1280, 720));
	Settings->ApplyResolutionSettings(false);
}

void ASweeperController::ToggleFullscreen()
{
	SetFullscreen(GEngine->GetGameUserSettings()->GetFullscreenMode() == EWindowMode::Windowed);
}

// Escape first leaves full screen, then pauses; pressing it again while paused (or on a menu screen) quits.
void ASweeperController::Leave()
{
	if (GEngine->GetGameUserSettings()->GetFullscreenMode() != EWindowMode::Windowed)
	{
		PauseIfPlaying();
		SetFullscreen(false);
		return;
	}
	ASweeperBoard* Current = Board();
	const ESweeperState State = Current ? Current->State : ESweeperState::Title;
	if (State == ESweeperState::Playing)
	{
		Current->TogglePause();
	}
	else if (State == ESweeperState::Paused || State == ESweeperState::Title
		|| State == ESweeperState::GameOver || State == ESweeperState::Finished)
	{
		UKismetSystemLibrary::QuitGame(this, this, EQuitPreference::Quit, false);
	}
}

// The controller's Menu button starts a game on a menu screen and pauses during play.
void ASweeperController::StartButton()
{
	ASweeperBoard* Current = Board();
	if (!Current) return;
	if (Current->State == ESweeperState::Playing || Current->State == ESweeperState::Paused) Current->TogglePause();
	else Current->Confirm();
}

void ASweeperController::Up() { if (Board()) Board()->Move('U'); }
void ASweeperController::Down() { if (Board()) Board()->Move('D'); }
void ASweeperController::Left() { if (Board()) Board()->Move('L'); }
void ASweeperController::Right() { if (Board()) Board()->Move('R'); }
void ASweeperController::Confirm() { if (Board()) Board()->Confirm(); }
void ASweeperController::Restart() { if (Board()) Board()->Restart(); }
void ASweeperController::Pause() { if (Board()) Board()->TogglePause(); }

void ASweeperHUD::Text(const FString& Value, float X, float Y, int32 Size, const FLinearColor& Color, bool Centered)
{
	const float Scale = Canvas->ClipY / Height;
	// The canvas can only draw Slate fonts that come from a font asset.
	const FSlateFontInfo Font(LoadObject<UObject>(nullptr, TEXT("/Engine/EngineFonts/Roboto.Roboto")),
		FMath::RoundToInt(Size * Scale), TEXT("BoldItalic"));
	FCanvasTextItem Item(FVector2D(X * Canvas->ClipX / Width, Y * Scale), FText::FromString(Value), Font, Color);
	Item.bCentreX = Centered;
	Item.bCentreY = true;
	Item.EnableShadow(FLinearColor(0, 0, 0, 0.8f));
	Canvas->DrawItem(Item);
}

// Filled convex polygon.
void ASweeperHUD::Shape(const TArray<FVector2D>& Points, const FLinearColor& Color)
{
	const FVector2D Scale(Canvas->ClipX / Width, Canvas->ClipY / Height);
	for (int32 I = 1; I + 1 < Points.Num(); ++I)
	{
		FCanvasTriangleItem Triangle(Points[0] * Scale, Points[I] * Scale, Points[I + 1] * Scale, GWhiteTexture);
		Triangle.SetColor(Color);
		Triangle.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Triangle);
	}
}

void ASweeperHUD::Box(float X, float Y, float W, float H, const FLinearColor& Color)
{
	Shape({{X, Y}, {X + W, Y}, {X + W, Y + H}, {X, Y + H}}, Color);
}

void ASweeperHUD::Frame(float X, float Y, float W, float H)
{
	Box(X, Y, W, H, Amber * 0.7f);
	Box(X + 2, Y + 2, W - 4, H - 4, Panel);
}

void ASweeperHUD::Slashes(float X, float Y, float H)
{
	for (int32 I = 0; I < 3; ++I)
	{
		const float Left = X + I * 20;
		Shape({{Left + H * 0.6f, Y}, {Left + H * 0.6f + 11, Y}, {Left + 11, Y + H}, {Left, Y + H}}, Amber);
	}
}

void ASweeperHUD::Helmet(float X, float Y, bool Alive)
{
	const FLinearColor Shell = Alive ? Amber : FLinearColor(0.08f, 0.07f, 0.06f);
	TArray<FVector2D> Dome;
	for (int32 I = 0; I <= 12; ++I)
	{
		const float A = PI + PI * I / 12;
		Dome.Add(FVector2D(X + FMath::Cos(A) * 14, Y + 2 + FMath::Sin(A) * 15));
	}
	Dome.Add(FVector2D(X + 12, Y + 13));
	Dome.Add(FVector2D(X - 12, Y + 13));
	Shape(Dome, Shell);
	Box(X - 9, Y - 1, 18, 8, Panel);
}

void ASweeperHUD::DrawHUD()
{
	Super::DrawHUD();
	const ASweeperGameMode* Mode = GetWorld()->GetAuthGameMode<ASweeperGameMode>();
	const ASweeperBoard* Board = Mode ? Mode->Board : nullptr;
	if (!Board || !Canvas) return;

	if (Board->LevelCount() == 0)
	{
		Text(TEXT("Content/Data/levels.json ontbreekt"), 640, 360, 26, Red);
		return;
	}
	if (Board->Flash > 0.f)
	{
		Box(0, 0, Width, Height, FLinearColor(1.f, 0.6f, 0.2f, Board->Flash * 0.6f));
	}

	// Top bar.
	Box(0, 0, Width, 52, Panel);
	Box(0, 50, Width, 2, Amber * 0.6f);
	Shape({{0, 0}, {400, 0}, {374, 46}, {0, 46}}, Panel);
	Slashes(18, 12, 26);
	Text(TEXT("TUNNEL RESCUE"), 90, 25, 23, Cream, false);
	// Smoothed, so the number stays readable.
	const float Delta = FApp::GetDeltaTime();
	FrameSeconds = FrameSeconds > 0.f ? FMath::Lerp(FrameSeconds, Delta, 0.05f) : Delta;
	if (FrameSeconds > 0.f)
	{
		Text(FString::Printf(TEXT("%.0f FPS"), 1.f / FrameSeconds), 440, 26, 14, Cream);
	}
	Shape({{526, 8}, {700, 8}, {692, 42}, {518, 42}}, Amber);
	Text(FString::Printf(TEXT("SECTOR %02d"), Board->LevelIndex + 1), 609, 25, 16, Panel);

	Frame(800, 7, 142, 37);
	Text(TEXT("TIME"), 814, 26, 13, Cream, false);
	const bool bLowTime = Board->TimeLeft < 5.f && Board->State != ESweeperState::Defused && Board->State != ESweeperState::Finished;
	Text(FString::FromInt(Board->TicksLeft()), 898, 25, 19, bLowTime ? Red : Amber);
	Frame(972, 7, 152, 37);
	Text(TEXT("SCORE"), 986, 26, 13, Cream, false);
	Text(FString::FromInt(Board->Score), 1086, 25, 19, Amber);
	for (int32 I = 0; I < 3; ++I)
	{
		Helmet(1168 + I * 36, 25, I < Board->Lives);
	}

	// Bottom bar.
	Box(0, 678, Width, 42, Panel);
	Box(0, 678, Width, 2, Amber * 0.6f);
	Slashes(30, 688, 22);
	Text(TEXT("Bereik de bom voor de tijd om is"), 108, 699, 15, Cream, false);
	Text(TEXT("F SCHERM"), 470, 699, 14, Cream, false);
	Text(TEXT("ESC STOPPEN"), 600, 699, 14, Cream, false);
	Text(TEXT("PIJLTJES / ZQSD"), 770, 699, 14, Cream, false);
	Text(TEXT("DUWEN"), 938, 699, 14, Amber, false);
	Text(TEXT("R"), 1040, 699, 14, Cream, false);
	Text(TEXT("ONTPLOFFEN"), 1062, 699, 14, Amber, false);
	Text(TEXT("P PAUZE"), 1188, 699, 14, Cream, false);

	const auto Banner = [this](const FString& Title, const FString& Line, const FLinearColor& Color)
	{
		Box(0, 290, Width, 140, FLinearColor(0.005f, 0.005f, 0.006f, 0.85f));
		Box(0, 290, Width, 3, Amber);
		Box(0, 427, Width, 3, Amber);
		Text(Title, 640, Line.IsEmpty() ? 360.f : 342.f, 46, Color);
		if (!Line.IsEmpty()) Text(Line, 640, 398, 18, Cream);
	};
	switch (Board->State)
	{
	case ESweeperState::Title: Banner(TEXT("TUNNEL RESCUE"), TEXT("Enter of A om te starten  ·  Esc om te stoppen"), Amber); break;
	case ESweeperState::Paused: Banner(TEXT("PAUZE"), TEXT("P of Menu om verder te spelen  ·  Esc om te stoppen"), Amber); break;
	case ESweeperState::Defused:
		Shape({{458, 620}, {832, 620}, {822, 664}, {448, 664}}, Amber);
		Text(TEXT("BOM ONSCHADELIJK"), 640, 642, 22, Panel);
		break;
	case ESweeperState::Exploded:
		if (Board->StateTime > 0.3f) Banner(TEXT("BOEM!"), TEXT(""), Red);
		break;
	case ESweeperState::GameOver: Banner(TEXT("GAME OVER"), TEXT("Enter om opnieuw te beginnen"), Red); break;
	case ESweeperState::Finished: Banner(TEXT("SECTOR VEILIG"), TEXT("Enter om opnieuw te spelen"), Amber); break;
	default: break;
	}
}
