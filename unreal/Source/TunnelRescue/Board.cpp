#include "Board.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/TextureCube.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
	constexpr float Cell = 200.f;
	constexpr float WalkDuration = 0.14f;
	constexpr float PushDuration = 0.18f;
	constexpr float TickSeconds = 0.5f;
	constexpr float TallyDelay = 0.8f;
	constexpr float TallyRate = 0.085f;
	constexpr int32 StartLives = 3;
	constexpr float CameraPitch = -61.f;
	constexpr float CameraDistance = 4350.f;

	// Rows run away from the camera (+X is up on screen), columns to the right (+Y).
	FVector GridPos(float Row, float Col, float Height = 0.f)
	{
		return FVector((Sweeper::Rows / 2.f - Row) * Cell, (Col - Sweeper::Cols / 2.f) * Cell, Height);
	}

	FVector CellPos(FIntPoint P)
	{
		return GridPos(P.X + 0.5f, P.Y + 0.5f);
	}

	FVector EdgePos(const FString& Edge)
	{
		const int32 R = Edge[1] - '0';
		const int32 C = Edge[2] - '0';
		return Edge[0] == 'h' ? GridPos(R, C + 0.5f) : GridPos(R + 0.5f, C);
	}

	// Direction pointing out of the maze for an edge on the outer wall.
	FVector Outward(const FString& Edge)
	{
		if (Edge[0] == 'h') return FVector(Edge[1] == '0' ? 1 : -1, 0, 0);
		return FVector(0, Edge[2] == '0' ? -1 : 1, 0);
	}

	FVector BombPos(const FString& Edge)
	{
		return EdgePos(Edge) + Outward(Edge) * 75.f;
	}

	FShape Dome(float Radius, float Squash = 1.f, int32 Segments = 20)
	{
		TArray<FVector2D> Profile;
		for (int32 I = 0; I <= 10; ++I)
		{
			const float A = PI * I / 10 - PI / 2;
			Profile.Add(FVector2D(FMath::Cos(A) * Radius, FMath::Sin(A) * Radius * Squash));
		}
		return FShape::Lathe(Profile, Segments);
	}

	// Upright cylinder with chamfered rims, its base at the origin.
	FShape Drum(float Radius, float Height, float Bevel, int32 Segments = 18)
	{
		return FShape::Lathe({{0, 0}, {Radius - Bevel, 0}, {Radius, Bevel}, {Radius, Height - Bevel},
			{Radius - Bevel, Height}, {0, Height}}, Segments);
	}

	void DestroyTree(USceneComponent* Root)
	{
		if (!Root) return;
		TArray<USceneComponent*> Children;
		Root->GetChildrenComponents(true, Children);
		for (USceneComponent* Child : Children) Child->DestroyComponent();
		Root->DestroyComponent();
	}
}

ASweeperBoard::ASweeperBoard()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	Camera->FieldOfView = 30.f;
	Camera->bConstrainAspectRatio = true;
	Camera->AspectRatio = 16.f / 9.f;
}

void ASweeperBoard::BeginPlay()
{
	Super::BeginPlay();
	PlaceCamera(FVector::ZeroVector);
	CreateLooks();
	BuildLights();
	BuildScenery();
	BuildPlayer();
	if (Sweeper::LoadLevels(Levels))
	{
		LoadLevel(0);
		SetState(ESweeperState::Title);
	}
}

void ASweeperBoard::PlaceCamera(const FVector& Offset)
{
	const FRotator Look(CameraPitch, 0.f, 0.f);
	Camera->SetWorldLocationAndRotation(FVector(10, 0, 0) - Look.Vector() * CameraDistance + Offset, Look);
}

void ASweeperBoard::CreateLooks()
{
	UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Surface.M_Surface"));
	UMaterialInterface* Glow = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Materials/M_Glow.M_Glow"));
	Looks.SetNum(static_cast<int32>(ELook::Count));

	const auto Solid = [&](ELook Look, const TCHAR* Texture, const FLinearColor& Tint, float Metallic, float Roughness)
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Surface, this);
		if (!Material) return;
		for (const TCHAR* Suffix : {TEXT(""), TEXT("_N")})
		{
			const FString Path = FString::Printf(TEXT("/Game/Textures/T_%s%s.T_%s%s"), Texture, Suffix, Texture, Suffix);
			Material->SetTextureParameterValue(*Suffix ? TEXT("Normal") : TEXT("Albedo"), LoadObject<UTexture>(nullptr, *Path));
		}
		Material->SetVectorParameterValue(TEXT("Color"), Tint);
		Material->SetScalarParameterValue(TEXT("Metallic"), Metallic);
		Material->SetScalarParameterValue(TEXT("Roughness"), Roughness);
		Looks[static_cast<int32>(Look)] = Material;
	};
	const auto Lit = [&](ELook Look, const FLinearColor& Color, float Strength)
	{
		UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(Glow, this);
		if (!Material) return;
		Material->SetVectorParameterValue(TEXT("Color"), Color);
		Material->SetScalarParameterValue(TEXT("Glow"), Strength);
		Looks[static_cast<int32>(Look)] = Material;
	};

	Solid(ELook::Concrete, TEXT("Concrete"), FLinearColor(1.f, 0.96f, 0.9f), 0.f, 0.8f);
	Solid(ELook::Post, TEXT("Concrete"), FLinearColor(0.78f, 0.74f, 0.7f), 0.1f, 0.7f);
	Solid(ELook::Floor, TEXT("Plate"), FLinearColor(0.95f, 0.95f, 1.f), 0.35f, 0.55f);
	Solid(ELook::Ground, TEXT("Plate"), FLinearColor(0.28f, 0.27f, 0.28f), 0.4f, 0.6f);
	Solid(ELook::Rock, TEXT("Rock"), FLinearColor(0.8f, 0.75f, 0.72f), 0.f, 0.9f);
	Solid(ELook::Pipe, TEXT("Rust"), FLinearColor(1.f, 0.9f, 0.85f), 0.65f, 0.42f);
	Solid(ELook::DarkSteel, TEXT("Metal"), FLinearColor(0.06f, 0.055f, 0.055f), 0.7f, 0.45f);
	Solid(ELook::Yellow, TEXT("Metal"), FLinearColor(0.95f, 0.48f, 0.015f), 0.25f, 0.42f);
	Solid(ELook::Blue, TEXT("Metal"), FLinearColor(0.02f, 0.09f, 0.55f), 0.1f, 0.5f);
	Solid(ELook::Suit, TEXT("Metal"), FLinearColor(0.72f, 0.42f, 0.02f), 0.05f, 0.62f);
	Solid(ELook::Black, TEXT("Metal"), FLinearColor(0.018f, 0.018f, 0.02f), 0.1f, 0.55f);
	Solid(ELook::Visor, TEXT("Metal"), FLinearColor(0.02f, 0.05f, 0.08f), 0.9f, 0.08f);
	Solid(ELook::Bomb, TEXT("Metal"), FLinearColor(0.85f, 0.09f, 0.008f), 0.35f, 0.3f);
	Solid(ELook::Hazard, TEXT("Hazard"), FLinearColor::White, 0.1f, 0.65f);
	Lit(ELook::LampGlow, FLinearColor(1.f, 0.48f, 0.11f), 9.f);
	Lit(ELook::TealGlow, FLinearColor(0.05f, 0.8f, 0.75f), 4.f);
	Lit(ELook::TrackGlow, FLinearColor(1.f, 0.42f, 0.01f), 1.3f);
	Lit(ELook::RedGlow, FLinearColor(1.f, 0.02f, 0.01f), 5.f);
	Lit(ELook::SparkGlow, FLinearColor(1.f, 0.55f, 0.08f), 14.f);
	Lit(ELook::GreenGlow, FLinearColor(0.04f, 1.f, 0.1f), 6.f);
}

USceneComponent* ASweeperBoard::Group(USceneComponent* Parent, const FVector& Location, const FRotator& Rotation)
{
	USceneComponent* Scene = NewObject<USceneComponent>(this);
	Scene->SetupAttachment(Parent);
	Scene->SetRelativeLocationAndRotation(Location, Rotation);
	Scene->RegisterComponent();
	return Scene;
}

USceneComponent* ASweeperBoard::Add(USceneComponent* Parent, const FShape& Shape, ELook Look,
	const FVector& Location, const FRotator& Rotation, bool bShadow)
{
	UProceduralMeshComponent* Mesh = NewObject<UProceduralMeshComponent>(this);
	Mesh->SetupAttachment(Parent);
	Mesh->SetRelativeLocationAndRotation(Location, Rotation);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCastShadow(bShadow && Look < ELook::LampGlow);
	Mesh->CreateMeshSection_LinearColor(0, Shape.Vertices, Shape.Triangles, Shape.Normals, Shape.UVs,
		TArray<FLinearColor>(), Shape.Tangents, false);
	Mesh->SetMaterial(0, Looks[static_cast<int32>(Look)]);
	Mesh->RegisterComponent();
	return Mesh;
}

USceneComponent* ASweeperBoard::AddBox(USceneComponent* Parent, const FVector& Size, float Bevel, ELook Look,
	const FVector& Location, const FRotator& Rotation)
{
	return Add(Parent, FShape::Box(Size, Bevel), Look, Location, Rotation);
}

UPointLightComponent* ASweeperBoard::AddLight(USceneComponent* Parent, const FVector& Location,
	const FLinearColor& Color, float Intensity, float Radius, bool bShadow)
{
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(Parent);
	Light->SetRelativeLocation(Location);
	Light->IntensityUnits = ELightUnits::Unitless;
	Light->SetIntensity(Intensity);
	Light->SetLightColor(Color);
	Light->SetAttenuationRadius(Radius);
	Light->SetSourceRadius(12.f);
	Light->SetCastShadows(bShadow);
	Light->RegisterComponent();
	return Light;
}

void ASweeperBoard::BuildLights()
{
	UDirectionalLightComponent* Key = NewObject<UDirectionalLightComponent>(this);
	Key->SetupAttachment(RootComponent);
	Key->SetMobility(EComponentMobility::Movable);
	Key->SetWorldRotation(FRotator(-52.f, 38.f, 0.f));
	Key->SetIntensity(3.2f);
	Key->SetLightColor(FLinearColor(1.f, 0.84f, 0.66f));
	Key->DynamicShadowDistanceMovableLight = 7000.f;
	Key->RegisterComponent();

	FPostProcessSettings& Post = Camera->PostProcessSettings;
	if (UTextureCube* Ambient = LoadObject<UTextureCube>(nullptr,
		TEXT("/Engine/MapTemplates/Sky/DaylightAmbientCubemap.DaylightAmbientCubemap")))
	{
		Post.AmbientCubemap = Ambient;
		Post.bOverride_AmbientCubemapIntensity = true;
		Post.AmbientCubemapIntensity = 0.45f;
		Post.bOverride_AmbientCubemapTint = true;
		Post.AmbientCubemapTint = FLinearColor(0.55f, 0.66f, 0.9f);
	}
	Post.bOverride_AmbientOcclusionIntensity = true;
	Post.AmbientOcclusionIntensity = 0.8f;
	Post.bOverride_AmbientOcclusionRadius = true;
	Post.AmbientOcclusionRadius = 90.f;
	Post.bOverride_BloomIntensity = true;
	Post.BloomIntensity = 0.7f;
	Post.bOverride_VignetteIntensity = true;
	Post.VignetteIntensity = 0.75f;
	Post.bOverride_MotionBlurAmount = true;
	Post.MotionBlurAmount = 0.f;
}

void ASweeperBoard::BuildScenery()
{
	USceneComponent* Root = RootComponent;
	// Base ground, then the raised arena of steel plates (one plate per half cell).
	AddBox(Root, FVector(2600, 3600, 20), 2, ELook::Ground, FVector(0, 0, -40));
	AddBox(Root, FVector(Sweeper::Rows * Cell + 60, Sweeper::Cols * Cell + 60, 30), 8, ELook::DarkSteel, FVector(0, 0, -21));
	Add(Root, FShape::Box(FVector(Sweeper::Rows * Cell, Sweeper::Cols * Cell, 12), 1, 100.f), ELook::Floor, FVector(0, 0, -6));

	for (const float Side : {-1.f, 1.f})
	{
		// Painted hazard marks and drain vents next to the arena.
		for (const float X : {-150.f, 210.f})
		{
			AddBox(Root, FVector(170, 34, 4), 1, ELook::Hazard, FVector(X, Side * 800, -28));
		}
		for (const float X : {-330.f, 370.f})
		{
			AddBox(Root, FVector(130, 90, 8), 2, ELook::DarkSteel, FVector(X, Side * 810, -28));
			for (int32 I = -2; I <= 2; ++I)
			{
				AddBox(Root, FVector(8, 72, 8), 2, ELook::Black, FVector(X + I * 22, Side * 810, -23));
			}
		}

		// Pipes with flanges along the tunnel walls.
		const float Y = Side * 955;
		const TArray<FVector> Path = {{-900, Y, 40}, {300, Y, 40}, {420, Y + Side * 8, 60}, {500, Y + Side * 45, 80},
			{540, Y + Side * 130, 90}, {545, Y + Side * 400, 90}};
		Add(Root, FShape::Tube(Path, 52, 18, 160.f), ELook::Pipe, FVector::ZeroVector);
		for (const float X : {-430.f, -120.f, 290.f})
		{
			Add(Root, Drum(68, 36, 6), ELook::Pipe, FVector(X, Y, 40), FRotator(90, 0, 0));
		}
		Add(Root, FShape::Tube({{-900, Y - Side * 70, -5}, {900, Y - Side * 70, -5}}, 17), ELook::DarkSteel, FVector::ZeroVector);

		// Caged lamp on a steel bracket.
		const FVector Lamp(250, Side * 862, 70);
		AddBox(Root, FVector(130, 80, 40), 10, ELook::DarkSteel, Lamp - FVector(0, 0, 60));
		Add(Root, FShape::Lathe({{0, 0}, {30, 0}, {34, 30}, {28, 56}, {0, 68}}, 14), ELook::LampGlow, Lamp - FVector(0, 0, 34));
		for (int32 I = 0; I < 6; ++I)
		{
			const float A = PI * I / 3;
			const FVector Out(FMath::Cos(A) * 39, FMath::Sin(A) * 39, 0);
			Add(Root, FShape::Tube({Lamp + Out + FVector(0, 0, -36), Lamp + Out + FVector(0, 0, 24), Lamp + FVector(0, 0, 44)}, 3.5f, 6),
				ELook::DarkSteel, FVector::ZeroVector);
		}
		AddLight(Root, Lamp + FVector(0, -Side * 70, 100), FLinearColor(1.f, 0.45f, 0.1f), 9000.f, 900.f);

		const FVector Panel(-170, Side * 852, -5);
		AddBox(Root, FVector(130, 46, 40), 8, ELook::DarkSteel, Panel);
		AddBox(Root, FVector(96, 22, 8), 3, ELook::TealGlow, Panel + FVector(0, 0, 20));
		AddLight(Root, Panel + FVector(0, -Side * 40, 70), FLinearColor(0.05f, 0.8f, 0.75f), 1800.f, 450.f);
	}

	// Rough rock all around the chamber.
	FRandomStream Random(11);
	for (int32 I = 0; I < 110; ++I)
	{
		const bool Flank = I < 80;
		const float Side = I % 2 ? 1.f : -1.f;
		const FVector At = Flank
			? FVector(Random.FRandRange(-800, 900), Side * Random.FRandRange(1070, 1350), Random.FRandRange(-20, 90))
			: FVector(Side > 0 ? Random.FRandRange(690, 850) : -Random.FRandRange(720, 860),
				Random.FRandRange(-1000, 1000), Random.FRandRange(-60, 0));
		Add(Root, FShape::Rock(Random.FRandRange(90, Flank ? 170 : 130), I), ELook::Rock, At,
			FRotator(Random.FRandRange(-20, 20), Random.FRandRange(0, 360), 0));
	}
}

void ASweeperBoard::BuildPlayer()
{
	Player = Group(RootComponent, FVector::ZeroVector);
	USceneComponent* Figure = Group(Player, FVector::ZeroVector);
	Figure->SetRelativeScale3D(FVector(1.05f));

	for (const float Side : {-1.f, 1.f})
	{
		USceneComponent* Leg = Group(Figure, FVector(0, Side * 20, 58));
		AddBox(Leg, FVector(30, 29, 46), 11, ELook::Suit, FVector(0, 0, -20));
		AddBox(Leg, FVector(20, 26, 16), 7, ELook::Black, FVector(9, 0, -24));
		AddBox(Leg, FVector(46, 31, 18), 7, ELook::Black, FVector(7, 0, -49));
		Legs.Add(Leg);
	}

	Torso = Group(Figure, FVector(0, 0, 58));
	AddBox(Torso, FVector(48, 62, 20), 8, ELook::Black, FVector(0, 0, 4));
	AddBox(Torso, FVector(52, 70, 56), 22, ELook::Suit, FVector(0, 0, 36));
	AddBox(Torso, FVector(14, 46, 30), 5, ELook::Black, FVector(24, 0, 28));
	for (int32 I = -1; I <= 1; ++I)
	{
		AddBox(Torso, FVector(12, 13, 18), 4, ELook::DarkSteel, FVector(31, I * 15, 22));
	}
	AddBox(Torso, FVector(28, 50, 48), 10, ELook::DarkSteel, FVector(-35, 0, 38));
	AddBox(Torso, FVector(6, 14, 6), 2, ELook::RedGlow, FVector(-49, 0, 46));
	Add(Torso, Drum(28, 14, 5), ELook::DarkSteel, FVector(2, 0, 60));
	Add(Torso, Dome(32, 0.95f), ELook::Suit, FVector(2, 0, 92));
	AddBox(Torso, FVector(22, 42, 26), 9, ELook::Visor, FVector(26, 0, 90));
	AddBox(Torso, FVector(34, 10, 8), 3, ELook::Suit, FVector(2, 0, 123));

	for (const float Side : {-1.f, 1.f})
	{
		USceneComponent* Arm = Group(Torso, FVector(2, Side * 42, 52));
		Add(Arm, Dome(19), ELook::Suit, FVector::ZeroVector);
		AddBox(Arm, FVector(24, 23, 44), 10, ELook::Suit, FVector(0, Side * 3, -22));
		AddBox(Arm, FVector(28, 27, 14), 5, ELook::DarkSteel, FVector(0, Side * 3, -40));
		Add(Arm, Dome(15), ELook::Black, FVector(0, Side * 3, -55));
		Arms.Add(Arm);
	}
}

// Horizontal walls run along Y, vertical walls along X; both are built along local Y.
USceneComponent* ASweeperBoard::MakeWall(const FString& Edge)
{
	const bool Horizontal = Edge[0] == 'h';
	USceneComponent* Wall = Group(RootComponent, EdgePos(Edge), FRotator(0, Horizontal ? 0 : 90, 0));
	Add(Wall, FShape::Box(FVector(38, Cell - 40, 66), 5), ELook::Concrete, FVector(0, 0, 33));
	// Slightly different post sizes keep the two posts that share a corner from flickering.
	const float Post = Horizontal ? 48.f : 46.5f;
	for (const float End : {-1.f, 1.f})
	{
		const FVector At(0, End * Cell / 2, Post * 0.85f);
		AddBox(Wall, FVector(Post, Post, Post * 1.7f), 6, ELook::Post, At);
		Add(Wall, Dome(5, 0.6f, 8), ELook::DarkSteel, At + FVector(11, 0, Post * 0.85f));
		Add(Wall, Dome(5, 0.6f, 8), ELook::DarkSteel, At + FVector(-11, 0, Post * 0.85f));
	}
	if (Edge == TEXT("h02") || Edge == TEXT("h42") || Edge == TEXT("v10") || Edge == TEXT("v16"))
	{
		for (const float Offset : {-19.f, 19.f})
		{
			AddBox(Wall, FVector(43, 17, 69), 3, ELook::Blue, FVector(0, Offset, 33));
		}
	}
	return Wall;
}

USceneComponent* ASweeperBoard::MakeAlcove(const FString& Edge)
{
	// Local +X points out of the maze.
	USceneComponent* Alcove = Group(RootComponent, EdgePos(Edge), Outward(Edge).Rotation());
	Add(Alcove, FShape::Box(FVector(145, Cell, 14), 3), ELook::Floor, FVector(72, 0, -8));
	Add(Alcove, FShape::Box(FVector(34, Cell - 40, 66), 5), ELook::Concrete, FVector(145, 0, 33));
	for (const float Side : {-1.f, 1.f})
	{
		Add(Alcove, FShape::Box(FVector(115, 36, 64), 5), ELook::Concrete, FVector(73, Side * Cell / 2, 32));
		AddBox(Alcove, FVector(46, 47, 81), 6, ELook::Post, FVector(145, Side * Cell / 2, 40));
	}
	AddBox(Alcove, FVector(14, 60, 18), 4, ELook::DarkSteel, FVector(141, 0, 74));
	AddBox(Alcove, FVector(10, 46, 8), 2, ELook::LampGlow, FVector(135, 0, 76));
	AddLight(Alcove, FVector(105, 0, 130), FLinearColor(1.f, 0.55f, 0.18f), 1800.f, 330.f);
	return Alcove;
}

FBoardBomb ASweeperBoard::MakeBomb(const FString& Edge)
{
	FBoardBomb Bomb;
	Bomb.Edge = Edge;
	Bomb.Root = Group(RootComponent, BombPos(Edge));
	Bomb.Body = Group(Bomb.Root, FVector::ZeroVector);
	Add(Bomb.Body, Drum(62, 18, 6, 24), ELook::DarkSteel, FVector::ZeroVector);
	Add(Bomb.Body, Drum(60, 22, 4, 24), ELook::Hazard, FVector(0, 0, 14));
	Add(Bomb.Body, FShape::Lathe({{58, 34}, {58, 48}, {52, 70}, {40, 88}, {22, 100}, {0, 104}}, 24), ELook::Bomb, FVector::ZeroVector);
	Add(Bomb.Body, Drum(8, 18, 3, 10), ELook::DarkSteel, FVector(24, -16, 94));
	Add(Bomb.Body, Drum(8, 18, 3, 10), ELook::DarkSteel, FVector(24, 16, 94));
	// -Y is the left side on screen.
	Bomb.RedLamp = CastChecked<UMeshComponent>(Add(Bomb.Body, Dome(9, 1.f, 10), ELook::RedGlow, FVector(24, -16, 117)));
	Bomb.GreenLamp = CastChecked<UMeshComponent>(Add(Bomb.Body, Dome(9, 1.f, 10), ELook::Black, FVector(24, 16, 117)));

	// The countdown screen is tilted towards the camera.
	const FRotator Tilt(CameraPitch + 14.f, 0, 0);
	USceneComponent* Screen = Group(Bomb.Body, FVector(-46, 0, 94), Tilt);
	AddBox(Screen, FVector(18, 86, 46), 5, ELook::DarkSteel, FVector::ZeroVector);
	AddBox(Screen, FVector(6, 74, 34), 2, ELook::Black, FVector(-8, 0, 0));
	Bomb.Display = NewObject<UTextRenderComponent>(this);
	Bomb.Display->SetupAttachment(Screen);
	Bomb.Display->SetRelativeLocationAndRotation(FVector(-12, 0, 0), FRotator(0, 180, 0));
	Bomb.Display->SetHorizontalAlignment(EHTA_Center);
	Bomb.Display->SetVerticalAlignment(EVRTA_TextCenter);
	Bomb.Display->SetTextRenderColor(FColor(255, 45, 25));
	Bomb.Display->SetWorldSize(34.f);
	Bomb.Display->RegisterComponent();

	Bomb.Light = AddLight(Bomb.Root, FVector(-40, 0, 170), FLinearColor(1.f, 0.16f, 0.02f), 900.f, 320.f);
	return Bomb;
}

void ASweeperBoard::RefreshHints()
{
	bHintsDirty = false;
	for (USceneComponent* Hint : Hints) DestroyTree(Hint);
	Hints.Reset();
	for (const TCHAR Dir : {'U', 'D', 'L', 'R'})
	{
		FString From, To;
		if (!Maze.CanPush(Dir, From, To)) continue;
		const TObjectPtr<USceneComponent>* Wall = Walls.Find(From);
		if (!Wall) continue;

		USceneComponent* Clamps = Group(*Wall, FVector::ZeroVector);
		for (const float End : {-1.f, 1.f})
		{
			AddBox(Clamps, FVector(48, 24, 78), 5, ELook::Yellow, FVector(0, End * 66, 39));
			Add(Clamps, Dome(5, 0.7f, 8), ELook::DarkSteel, FVector(0, End * 66, 78));
		}
		Hints.Add(Clamps);

		const FVector Start = EdgePos(From);
		const FVector Way = (EdgePos(To) - Start).GetSafeNormal();
		USceneComponent* Track = Group(RootComponent, Start, Way.Rotation());
		for (const float Side : {-1.f, 1.f})
		{
			AddBox(Track, FVector(150, 9, 5), 1, ELook::DarkSteel, FVector(105, Side * 30, 2));
			AddBox(Track, FVector(150, 3, 3), 0, ELook::TrackGlow, FVector(105, Side * 22, 2));
		}
		for (const float X : {70.f, 100.f})
		{
			for (const float Side : {-1.f, 1.f})
			{
				AddBox(Track, FVector(25, 7, 3), 1, ELook::TrackGlow, FVector(X, Side * 8, 2), FRotator(0, -Side * 45, 0));
			}
		}
		Hints.Add(Track);
	}
}

void ASweeperBoard::LoadLevel(int32 Index)
{
	LevelIndex = Index;
	const Sweeper::FLevel& Level = Levels[Index];
	Maze.Load(Level);
	TimeLeft = Level.Time;

	for (USceneComponent* Hint : Hints) DestroyTree(Hint);
	Hints.Reset();
	for (auto& Pair : Walls) DestroyTree(Pair.Value);
	Walls.Reset();
	for (const FString& Edge : Level.Walls) Walls.Add(Edge, MakeWall(Edge));
	for (USceneComponent* Alcove : Alcoves) DestroyTree(Alcove);
	Alcoves.Reset();
	for (FBoardBomb& Bomb : Bombs) DestroyTree(Bomb.Root);
	Bombs.Reset();
	for (const FString& Edge : Level.Bombs)
	{
		Alcoves.Add(MakeAlcove(Edge));
		Bombs.Add(MakeBomb(Edge));
	}
	RefreshHints();

	WalkFrom = WalkTo = CellPos(Maze.Player);
	WalkT = BumpT = PushT = 1.f;
	PushPose = 0.f;
	PushedWall.Reset();
	Player->SetRelativeLocation(WalkTo);
	Player->SetRelativeRotation(FRotator(0, 180, 0));
	Player->SetVisibility(true, true);
	SetState(ESweeperState::Playing);
}

void ASweeperBoard::SetState(ESweeperState NewState)
{
	State = NewState;
	StateTime = 0.f;
}

int32 ASweeperBoard::TicksLeft() const
{
	return FMath::Max(0, FMath::CeilToInt(TimeLeft / TickSeconds - 1e-3f));
}

void ASweeperBoard::Move(TCHAR Dir)
{
	if (State != ESweeperState::Playing) return;
	const Sweeper::FMoveResult Result = Maze.Move(Dir);
	const FIntPoint D = Sweeper::Delta(Dir);
	const FVector Forward(-D.X, D.Y, 0);
	Player->SetRelativeRotation(Forward.Rotation());

	if (Result.Type == Sweeper::EMove::Bumped)
	{
		BumpDir = Forward;
		BumpT = 0.f;
		return;
	}
	PushPose = 0.f;
	if (Result.Type == Sweeper::EMove::Pushed)
	{
		for (USceneComponent* Hint : Hints) DestroyTree(Hint);
		Hints.Reset();
		TObjectPtr<USceneComponent> Wall;
		if (Walls.RemoveAndCopyValue(Result.From, Wall))
		{
			Walls.Add(Result.To, Wall);
			PushedWall = Result.To;
			PushFrom = EdgePos(Result.From);
			PushT = 0.f;
			PushPose = 0.45f;
			Burst(EdgePos(Result.To) + FVector(0, 0, 5), ELook::Post, 14, 220.f, 9.f);
		}
	}

	WalkFrom = Player->GetRelativeLocation();
	WalkFrom.Z = 0;
	WalkTo = Result.Type == Sweeper::EMove::Defused ? BombPos(Result.From) - Forward * 85.f : CellPos(Maze.Player);
	WalkT = 0.f;
	bHintsDirty = true;

	if (Result.Type == Sweeper::EMove::Defused)
	{
		for (FBoardBomb& Bomb : Bombs)
		{
			if (Bomb.Edge != Result.From) continue;
			Bomb.Display->SetText(FText::FromString(TEXT("SAFE")));
			Bomb.Display->SetTextRenderColor(FColor(80, 255, 90));
			Bomb.Light->SetLightColor(FLinearColor(0.1f, 1.f, 0.2f));
			Bomb.RedLamp->SetMaterial(0, Looks[static_cast<int32>(ELook::Black)]);
			Bomb.GreenLamp->SetMaterial(0, Looks[static_cast<int32>(ELook::GreenGlow)]);
			Burst(Bomb.Root->GetRelativeLocation() + FVector(0, 0, 100), ELook::TealGlow, 30, 450.f, 9.f);
			Burst(Bomb.Root->GetRelativeLocation() + FVector(0, 0, 100), ELook::LampGlow, 30, 450.f, 9.f);
		}
		Tally = TicksLeft();
		TallyWait = TallyDelay;
		SetState(ESweeperState::Defused);
	}
}

void ASweeperBoard::BlowUp()
{
	Lives -= 1;
	for (FBoardBomb& Bomb : Bombs)
	{
		const FVector At = Bomb.Root->GetRelativeLocation() + FVector(0, 0, 60);
		Burst(At, ELook::SparkGlow, 40, 750.f, 18.f);
		Burst(At, ELook::Bomb, 25, 600.f, 22.f);
		Burst(At, ELook::Black, 25, 450.f, 28.f);
		DestroyTree(Bomb.Root);
	}
	Bombs.Reset();
	Burst(Player->GetRelativeLocation() + FVector(0, 0, 80), ELook::Suit, 20, 500.f, 18.f);
	Player->SetVisibility(false, true);
	Shake = 40.f;
	Flash = 1.f;
	SetState(ESweeperState::Exploded);
}

void ASweeperBoard::Confirm()
{
	if (State != ESweeperState::Title && State != ESweeperState::GameOver && State != ESweeperState::Finished) return;
	if (Levels.IsEmpty()) return;
	Score = 0;
	Lives = StartLives;
	LoadLevel(0);
}

void ASweeperBoard::Restart()
{
	if (State == ESweeperState::Playing) BlowUp();
}

void ASweeperBoard::TogglePause()
{
	if (State == ESweeperState::Playing) State = ESweeperState::Paused;
	else if (State == ESweeperState::Paused) State = ESweeperState::Playing;
}

void ASweeperBoard::Burst(const FVector& At, ELook Look, int32 Count, float Speed, float Size)
{
	const FShape Chip = FShape::Box(FVector(Size), Size * 0.2f);
	for (int32 I = 0; I < Count; ++I)
	{
		FBoardParticle Particle;
		Particle.Mesh = Add(RootComponent, Chip, Look, At, FMath::VRand().Rotation(), false);
		Particle.Velocity = FMath::VRand() * Speed * FMath::FRandRange(0.3f, 1.f);
		Particle.Velocity.Z = FMath::Abs(Particle.Velocity.Z) + Speed * 0.3f;
		Particle.Life = FMath::FRandRange(0.4f, 1.1f);
		Particles.Add(Particle);
	}
}

void ASweeperBoard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Levels.IsEmpty() || State == ESweeperState::Paused) return;

	StateTime += DeltaSeconds;
	if (State == ESweeperState::Playing)
	{
		TimeLeft -= DeltaSeconds;
		if (TimeLeft <= 0.f)
		{
			TimeLeft = 0.f;
			BlowUp();
		}
	}
	else if (State == ESweeperState::Defused)
	{
		TallyWait -= DeltaSeconds;
		while (TallyWait <= 0.f && Tally > 0)
		{
			--Tally;
			++Score;
			TimeLeft = Tally * TickSeconds;
			TallyWait += Tally > 0 ? TallyRate : 0.6f;
		}
		if (Tally == 0 && TallyWait <= 0.f)
		{
			if (LevelIndex + 1 < Levels.Num()) LoadLevel(LevelIndex + 1);
			else SetState(ESweeperState::Finished);
		}
	}
	else if (State == ESweeperState::Exploded && StateTime > 2.6f)
	{
		if (Lives > 0) LoadLevel(LevelIndex);
		else SetState(ESweeperState::GameOver);
	}
	Animate(DeltaSeconds);
}

void ASweeperBoard::Animate(float DeltaSeconds)
{
	Clock += DeltaSeconds;
	Flash = FMath::Max(0.f, Flash - DeltaSeconds * 2.5f);
	Shake *= FMath::Exp(-DeltaSeconds * 6.f);

	WalkT = FMath::Min(1.f, WalkT + DeltaSeconds / WalkDuration);
	BumpT = FMath::Min(1.f, BumpT + DeltaSeconds / 0.15f);
	PushT = FMath::Min(1.f, PushT + DeltaSeconds / PushDuration);
	PushPose = FMath::Max(0.f, PushPose - DeltaSeconds);
	if (bHintsDirty && WalkT >= 1.f && PushT >= 1.f) RefreshHints();

	FVector At = FMath::InterpEaseOut(WalkFrom, WalkTo, WalkT, 2.f);
	At += BumpDir * FMath::Sin(BumpT * PI) * 18.f;
	const bool Happy = State == ESweeperState::Defused || State == ESweeperState::Finished;
	const float Step = WalkT < 1.f ? FMath::Sin(WalkT * PI) : 0.f;
	At.Z = Step * 8.f + (Happy && WalkT >= 1.f ? FMath::Abs(FMath::Sin(StateTime * 8.f)) * 35.f : 0.f);
	Player->SetRelativeLocation(At);

	const bool Pushing = PushPose > 0.f || BumpT < 1.f;
	for (int32 I = 0; I < Arms.Num(); ++I)
	{
		const float Side = I ? 1.f : -1.f;
		const float Swing = Happy ? 165.f : Pushing ? 88.f : Side * Step * 40.f + FMath::Sin(Clock * 2.5f) * 3.f;
		Arms[I]->SetRelativeRotation(FRotator(Swing, 0, 0));
		Legs[I]->SetRelativeRotation(FRotator(-Side * Step * 35.f, 0, 0));
	}
	Torso->SetRelativeRotation(FRotator(Pushing ? -16.f : 0.f, 0, 0));

	if (const TObjectPtr<USceneComponent>* Wall = Walls.Find(PushedWall))
	{
		(*Wall)->SetRelativeLocation(FMath::InterpEaseOut(PushFrom, EdgePos(PushedWall), PushT, 2.f));
	}

	const bool Urgent = State == ESweeperState::Playing && TimeLeft < 5.f;
	const float Pulse = FMath::Sin(Clock * (Urgent ? 18.f : 4.f));
	for (FBoardBomb& Bomb : Bombs)
	{
		if (State == ESweeperState::Defused || State == ESweeperState::Finished) continue;
		Bomb.Body->SetRelativeScale3D(FVector(1.f + FMath::Max(0.f, Pulse) * (Urgent ? 0.09f : 0.f)));
		Bomb.Display->SetText(FText::FromString(FString::FromInt(TicksLeft())));
		Bomb.Light->SetIntensity(900.f + Pulse * (Urgent ? 800.f : 200.f));
	}

	for (int32 I = Particles.Num() - 1; I >= 0; --I)
	{
		FBoardParticle& Particle = Particles[I];
		Particle.Age += DeltaSeconds;
		if (Particle.Age >= Particle.Life)
		{
			Particle.Mesh->DestroyComponent();
			Particles.RemoveAtSwap(I);
			continue;
		}
		Particle.Velocity.Z -= 1100.f * DeltaSeconds;
		Particle.Mesh->AddRelativeLocation(Particle.Velocity * DeltaSeconds);
		Particle.Mesh->SetRelativeScale3D(FVector(1.f - Particle.Age / Particle.Life));
	}

	PlaceCamera(FMath::VRand() * Shake);
}
