#pragma once

#include "Combat/BFSwordTrailRules.h"
#include "PSOPrecacheFwd.h"

class UMaterialInterface;
class UProceduralMeshComponent;
struct FPSOPrecacheParams;

// The recent samples of one trail sheet and the mesh section that shows them.
class BOSSFIGHT_API FBFTrailRibbon
{
public:
	explicit FBFTrailRibbon(int32 InSection = 0) : Section(InSection) {}

	// A sample of the same moment replaces the last one: a pose can be finalized twice in one frame.
	void Add(const FBFSwordTrailSample& Sample);
	// Moves the newest sample. The shake of a hit stop would make the sheet jagged with a sample for every frame.
	void MoveLast(const FBFSwordTrailSample& Sample);
	void Prune(double Now, float Lifetime, bool bRecording);
	void Reset() { Samples.Reset(); }
	// Points are newest first. U runs from 0 now to 1 at Span seconds ago. The tangent is the way the edge went.
	void Draw(UProceduralMeshComponent& Mesh, TConstArrayView<FBFSwordTrailPoint> Points, float Span, const FLinearColor& Color) const;

	// Asks for the pipeline states a sheet draws with. UProceduralMeshComponent asks for none, so the first sheet would stop the game while
	// the driver compiles them.
	static void CollectPSOPrecacheData(UMaterialInterface* Material, const FPSOPrecacheParams& BaseParams, FMaterialInterfacePSOPrecacheParamsList& OutParams);

	TConstArrayView<FBFSwordTrailSample> GetSamples() const { return Samples; }
	bool IsEmpty() const { return Samples.IsEmpty(); }
	int32 GetSection() const { return Section; }

private:
	TArray<FBFSwordTrailSample> Samples;
	int32 Section = 0;
};
