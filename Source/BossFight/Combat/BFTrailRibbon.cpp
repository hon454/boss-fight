#include "Combat/BFTrailRibbon.h"

#include "LocalVertexFactory.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "PSOPrecache.h"

void FBFTrailRibbon::Add(const FBFSwordTrailSample& Sample)
{
	if (!Samples.IsEmpty() && Samples.Last().Time >= Sample.Time)
	{
		Samples.Last() = Sample;
	}
	else
	{
		Samples.Add(Sample);
	}
}

void FBFTrailRibbon::MoveLast(const FBFSwordTrailSample& Sample)
{
	if (!Samples.IsEmpty())
	{
		Samples.Last() = Sample;
	}
}

void FBFTrailRibbon::Prune(double Now, float Lifetime, bool bRecording)
{
	// Keep one sample past the lifetime for the cut and one more as the curve's neighbour.
	while (Samples.Num() >= 3 && Now - Samples[2].Time > Lifetime)
	{
		Samples.RemoveAt(0, EAllowShrinking::No);
	}
	if (!bRecording && !Samples.IsEmpty() && Now - Samples.Last().Time > Lifetime)
	{
		Samples.Reset();
	}
}

void FBFTrailRibbon::CollectPSOPrecacheData(UMaterialInterface* Material, const FPSOPrecacheParams& BaseParams, FMaterialInterfacePSOPrecacheParamsList& OutParams)
{
	if (!Material)
	{
		return;
	}
	FMaterialInterfacePSOPrecacheParams& Params = OutParams.AddDefaulted_GetRef();
	Params.MaterialInterface = Material;
	Params.PSOPrecacheParams = BaseParams;
	// The vertex factory of UProceduralMeshComponent's sections.
	Params.VertexFactoryDataList.Add(FPSOPrecacheVertexFactoryData(&FLocalVertexFactory::StaticType));
}

void FBFTrailRibbon::Draw(UProceduralMeshComponent& Mesh, TConstArrayView<FBFSwordTrailPoint> Points, float Span, const FLinearColor& Color) const
{
	if (Points.Num() < 2)
	{
		const FProcMeshSection* Shown = Mesh.GetProcMeshSection(Section);
		if (Shown && !Shown->ProcVertexBuffer.IsEmpty())
		{
			Mesh.ClearMeshSection(Section);
		}
		return;
	}

	TArray<FVector> Vertices;
	TArray<FVector2D> UVs;
	TArray<FLinearColor> Colors;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	TArray<FProcMeshTangent> Tangents;
	Vertices.Reserve(Points.Num() * 2);
	UVs.Reserve(Points.Num() * 2);
	Colors.Init(Color, Points.Num() * 2);
	Triangles.Reserve((Points.Num() - 1) * 6);
	Normals.Reserve(Points.Num() * 2);
	Tangents.Reserve(Points.Num() * 2);
	for (int32 Index = 0; Index < Points.Num(); ++Index)
	{
		const float U = FMath::Clamp(Points[Index].Age / Span, 0.f, 1.f);
		Vertices.Add(Points[Index].Hilt);
		Vertices.Add(Points[Index].Tip);
		UVs.Add(FVector2D(U, 0.f));
		UVs.Add(FVector2D(U, 1.f));
		const FBFSwordTrailPoint& Newer = Points[FMath::Max(Index - 1, 0)];
		const FBFSwordTrailPoint& Older = Points[FMath::Min(Index + 1, Points.Num() - 1)];
		const FVector Across = Points[Index].Tip - Points[Index].Hilt;
		for (const FVector& Way : { Newer.Hilt - Older.Hilt, Newer.Tip - Older.Tip })
		{
			Tangents.Emplace(Way.GetSafeNormal(), false);
			// The engine squares the tangent with the normal, so the normal must be square to the way.
			Normals.Add((Way ^ Across).GetSafeNormal());
		}
		if (Index > 0)
		{
			const int32 Hilt = Index * 2;
			Triangles.Append({Hilt - 2, Hilt - 1, Hilt, Hilt - 1, Hilt + 1, Hilt});
		}
	}
	Mesh.CreateMeshSection_LinearColor(Section, Vertices, Triangles, Normals, UVs, Colors, Tangents, false);
}
