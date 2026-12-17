#pragma once

#include "Combat/BFSwordTrailRules.h"
#include "Combat/BFWeaponDefinition.h"
#include "ProceduralMeshComponent.h"
#include "BFSwordTrailComponent.generated.h"

class USkeletalMeshComponent;

// Draws the sheet a blade sweeps while a trail notify is open. Each time the body pose is final it records the blade's hilt
// and tip, then rebuilds a mesh through the recent samples (BFSwordTrailRules). The mesh is in world space.
UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFSwordTrailComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UBFSwordTrailComponent(const FObjectInitializer& ObjectInitializer);

	void SetWeapon(USkeletalMeshComponent* InWeaponMesh, const FBFWeaponSweepShape& InShape, const FBFWeaponTrail& InTrail);

	// Starts recording the blade. Overlapping notifies nest; the trail stops when the last one ends.
	void StartTrail();
	void StopTrail();
	// Stops recording and drops the sheet at once.
	void ClearTrail();

	bool IsRecording() const { return ActiveCount > 0; }
	int32 GetSampleCount() const { return Samples.Num(); }
	// Logs the values in use, console overrides applied (BF.Trail.Print).
	void PrintTunedTrail() const;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void OnPoseFinalized();
	void RebuildMesh(const FBFWeaponTrail& Tuned);
	// The weapon's trail settings with any BF.Trail.* console overrides applied (not in Shipping).
	FBFWeaponTrail GetTunedTrail() const;
	// How far the sheet's hilt edge moves along the blade from the sweep start (BF.Trail.HiltOffset), in cm.
	static float GetHiltOffset();
	void UnbindPoseMesh();

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> PoseMesh;

	FBFWeaponSweepShape Shape;
	FBFWeaponTrail Trail;
	TArray<FBFSwordTrailSample> Samples;
	double Clock = 0.0;
	int32 ActiveCount = 0;
	bool bHasSection = false;
	FDelegateHandle PoseFinalizedHandle;
};
