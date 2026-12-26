#pragma once

#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"

// Small mesh generator for bevelled and rounded shapes. UVs repeat every Tile units.
struct FShape
{
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	TArray<FProcMeshTangent> Tangents;
	float Tile = 100.f;

	void Triangle(const FVector& A, const FVector& B, const FVector& C,
		const FVector& NA, const FVector& NB, const FVector& NC);
	void Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D,
		const FVector& NA, const FVector& NB, const FVector& NC, const FVector& ND);

	// Box with chamfered edges, centred on the origin.
	static FShape Box(const FVector& Size, float Bevel, float Tile = 100.f);
	// Surface of revolution around Z; the profile holds (radius, height) from bottom to top.
	static FShape Lathe(const TArray<FVector2D>& Profile, int32 Segments, float Tile = 100.f);
	// Round tube along a path.
	static FShape Tube(const TArray<FVector>& Path, float Radius, int32 Sides = 14, float Tile = 100.f);
	static FShape Rock(float Radius, int32 Seed);
};
