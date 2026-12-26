#include "Shapes.h"

void FShape::Triangle(const FVector& A, const FVector& B, const FVector& C,
	const FVector& NA, const FVector& NB, const FVector& NC)
{
	const FVector Face = NA + NB + NC;
	// Unreal's front faces satisfy (C - A) x (B - A) pointing outwards; swap when needed.
	const bool Flip = FVector::DotProduct(FVector::CrossProduct(C - A, B - A), Face) < 0;
	const FVector Positions[3] = {A, Flip ? C : B, Flip ? B : C};
	const FVector Directions[3] = {NA, Flip ? NC : NB, Flip ? NB : NC};
	const FVector Abs = Face.GetAbs();
	for (int32 I = 0; I < 3; ++I)
	{
		const FVector& P = Positions[I];
		Triangles.Add(Vertices.Add(P));
		Normals.Add(Directions[I].GetSafeNormal());
		if (Abs.Z >= Abs.X && Abs.Z >= Abs.Y)
		{
			UVs.Add(FVector2D(P.Y, -P.X) / Tile);
			Tangents.Add(FProcMeshTangent(0, 1, 0));
		}
		else if (Abs.X >= Abs.Y)
		{
			UVs.Add(FVector2D(P.Y, -P.Z) / Tile);
			Tangents.Add(FProcMeshTangent(0, 1, 0));
		}
		else
		{
			UVs.Add(FVector2D(P.X, -P.Z) / Tile);
			Tangents.Add(FProcMeshTangent(1, 0, 0));
		}
	}
}

void FShape::Quad(const FVector& A, const FVector& B, const FVector& C, const FVector& D,
	const FVector& NA, const FVector& NB, const FVector& NC, const FVector& ND)
{
	Triangle(A, B, C, NA, NB, NC);
	Triangle(A, C, D, NA, NC, ND);
}

FShape FShape::Box(const FVector& Size, float Bevel, float InTile)
{
	FShape Shape;
	Shape.Tile = InTile;
	const FVector H = Size * 0.5f;
	const float B = FMath::Min3(static_cast<double>(Bevel), H.GetMin() * 0.95, H.GetMin());
	const auto Axis = [](int32 I, float Sign)
	{
		FVector V = FVector::ZeroVector;
		V[I] = Sign;
		return V;
	};
	// The vertex of the corner with signs S that lies on the face of axis I.
	const auto Point = [&H, B](const FVector& S, int32 I)
	{
		FVector P = S * (H - FVector(B));
		P[I] = S[I] * H[I];
		return P;
	};
	for (int32 I = 0; I < 3; ++I)
	{
		const int32 J = (I + 1) % 3, K = (I + 2) % 3;
		for (const float SI : {-1.f, 1.f})
		{
			FVector S;
			S[I] = SI;
			FVector P[4];
			const float Corners[4][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}};
			for (int32 C = 0; C < 4; ++C)
			{
				S[J] = Corners[C][0];
				S[K] = Corners[C][1];
				P[C] = Point(S, I);
			}
			const FVector N = Axis(I, SI);
			Shape.Quad(P[0], P[1], P[2], P[3], N, N, N, N);
		}
		// Edges running along axis I, between the faces J and K.
		for (const float SJ : {-1.f, 1.f})
		{
			for (const float SK : {-1.f, 1.f})
			{
				FVector Low, High;
				Low[I] = -1.f;
				High[I] = 1.f;
				Low[J] = High[J] = SJ;
				Low[K] = High[K] = SK;
				const FVector NJ = Axis(J, SJ), NK = Axis(K, SK);
				Shape.Quad(Point(Low, J), Point(High, J), Point(High, K), Point(Low, K), NJ, NJ, NK, NK);
			}
		}
	}
	for (int32 Corner = 0; Corner < 8; ++Corner)
	{
		const FVector S(Corner & 1 ? 1 : -1, Corner & 2 ? 1 : -1, Corner & 4 ? 1 : -1);
		Shape.Triangle(Point(S, 0), Point(S, 1), Point(S, 2), Axis(0, S.X), Axis(1, S.Y), Axis(2, S.Z));
	}
	return Shape;
}

FShape FShape::Lathe(const TArray<FVector2D>& Profile, int32 Segments, float InTile)
{
	FShape Shape;
	Shape.Tile = InTile;
	const auto At = [Segments](const FVector2D& P, int32 S)
	{
		const float A = 2.f * PI * S / Segments;
		return FVector(FMath::Cos(A) * P.X, FMath::Sin(A) * P.X, P.Y);
	};
	for (int32 I = 0; I + 1 < Profile.Num(); ++I)
	{
		const FVector2D Step = Profile[I + 1] - Profile[I];
		const FVector2D Side = FVector2D(Step.Y, -Step.X).GetSafeNormal();
		for (int32 S = 0; S < Segments; ++S)
		{
			const auto Normal = [&Side, Segments](int32 Index)
			{
				const float A = 2.f * PI * Index / Segments;
				return FVector(FMath::Cos(A) * Side.X, FMath::Sin(A) * Side.X, Side.Y);
			};
			const FVector A = At(Profile[I], S), B = At(Profile[I], S + 1);
			const FVector C = At(Profile[I + 1], S + 1), D = At(Profile[I + 1], S);
			const FVector N0 = Normal(S), N1 = Normal(S + 1);
			if (Profile[I].X > 0.01f) Shape.Triangle(A, B, C, N0, N1, N1);
			if (Profile[I + 1].X > 0.01f) Shape.Triangle(A, C, D, N0, N1, N0);
		}
	}
	return Shape;
}

FShape FShape::Tube(const TArray<FVector>& Path, float Radius, int32 Sides, float InTile)
{
	FShape Shape;
	Shape.Tile = InTile;
	TArray<FVector> Ring, Normal;
	TArray<FVector> Previous, PreviousNormal;
	for (int32 I = 0; I < Path.Num(); ++I)
	{
		const FVector Forward = (Path[FMath::Min(I + 1, Path.Num() - 1)] - Path[FMath::Max(I - 1, 0)]).GetSafeNormal();
		const FVector Right = FVector::CrossProduct(Forward, FMath::Abs(Forward.Z) > 0.9f ? FVector(1, 0, 0) : FVector(0, 0, 1)).GetSafeNormal();
		const FVector Up = FVector::CrossProduct(Right, Forward);
		Ring.Reset();
		Normal.Reset();
		for (int32 S = 0; S <= Sides; ++S)
		{
			const float A = 2.f * PI * S / Sides;
			const FVector N = Right * FMath::Cos(A) + Up * FMath::Sin(A);
			Normal.Add(N);
			Ring.Add(Path[I] + N * Radius);
		}
		for (int32 S = 0; I > 0 && S < Sides; ++S)
		{
			Shape.Quad(Previous[S], Previous[S + 1], Ring[S + 1], Ring[S],
				PreviousNormal[S], PreviousNormal[S + 1], Normal[S + 1], Normal[S]);
		}
		Previous = Ring;
		PreviousNormal = Normal;
	}
	return Shape;
}

FShape FShape::Rock(float Radius, int32 Seed)
{
	FShape Shape;
	Shape.Tile = 220.f;
	FRandomStream Random(Seed);
	constexpr int32 Rings = 6, Segments = 9;
	TArray<FVector> Points;
	for (int32 R = 0; R <= Rings; ++R)
	{
		const float Pitch = PI * R / Rings - PI / 2;
		for (int32 S = 0; S < Segments; ++S)
		{
			const float Yaw = 2.f * PI * (S + (R % 2) * 0.5f) / Segments;
			const float Distance = Radius * (R == 0 || R == Rings ? 0.85f : Random.FRandRange(0.65f, 1.25f));
			Points.Add(FVector(FMath::Cos(Pitch) * FMath::Cos(Yaw), FMath::Cos(Pitch) * FMath::Sin(Yaw),
				FMath::Sin(Pitch)) * Distance);
		}
	}
	// Flat shaded facets.
	const auto Facet = [&Shape](const FVector& A, const FVector& B, const FVector& C)
	{
		FVector N = FVector::CrossProduct(B - A, C - A).GetSafeNormal();
		if (N.IsNearlyZero()) return;
		if (FVector::DotProduct(N, A + B + C) < 0) N = -N;
		Shape.Triangle(A, B, C, N, N, N);
	};
	for (int32 R = 0; R < Rings; ++R)
	{
		for (int32 S = 0; S < Segments; ++S)
		{
			const int32 A = R * Segments + S, B = R * Segments + (S + 1) % Segments;
			const int32 C = A + Segments, D = B + Segments;
			Facet(Points[A], Points[B], Points[C]);
			Facet(Points[B], Points[D], Points[C]);
		}
	}
	return Shape;
}
