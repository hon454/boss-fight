#pragma once

#include "Combat/BFTrailRibbon.h"
#include "ProceduralMeshComponent.h"
#include "BFBossClawTrailComponent.generated.h"

class UAnimMontage;
class UBFBossAttackDefinition;
class UBFBossClawTrailSettings;
class USkeletalMeshComponent;

// Draws the sheets a boss's claws leave in the attacks its settings list. It reads the hit windows from the attack's montage and
// shapes, and the claws from the final pose of each frame. The mesh is in world space.
UCLASS(ClassGroup = Combat)
class BOSSFIGHT_API UBFBossClawTrailComponent : public UProceduralMeshComponent
{
	GENERATED_BODY()

public:
	UBFBossClawTrailComponent(const FObjectInitializer& ObjectInitializer);

	// Empty draws no trail.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Claw Trail")
	TObjectPtr<const UBFBossClawTrailSettings> Settings;

	void BeginAttack(const UBFBossAttackDefinition& Attack);
	// What is drawn stays for its lifetime.
	void EndAttack();
	void ClearTrail();

	bool IsDrawing() const;
	bool IsEmpty() const { return Ribbons.IsEmpty(); }

	virtual void CollectPSOPrecacheData(const FPSOPrecacheParams& BaseParams, FMaterialInterfacePSOPrecacheParamsList& OutParams) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FWindow
	{
		FFloatInterval Seconds;
		int32 Paw = INDEX_NONE;
	};

	struct FMoment
	{
		float Position = 0.f;
		double Time = 0.0;
		// The claws' tips of each paw, in world space.
		TArray<TArray<FVector>> Tips;
	};

	struct FRibbon
	{
		// One for each claw.
		TArray<FBFTrailRibbon> Sheets;
		int32 Paw = INDEX_NONE;
		double StartTime = 0.0;
		bool bRecording = false;
	};

	void OnPoseFinalized();
	void Record(double DeltaSeconds);
	void Draw();
	TOptional<FMoment> TakeMoment() const;
	// One for each claw of the paw.
	TArray<FBFSwordTrailSample> MakeSamples(const FMoment& Moment, int32 Paw) const;
	FRibbon* FindRecording(int32 Paw);
	// When the trail of the paw may start, given that its claws moved from the last moment to this one. Unset when nothing is drawn.
	TOptional<double> FindStartTime(const FMoment& From, const FMoment& To, int32 Paw) const;
	void Begin(const FMoment& From, const FMoment& To, int32 Paw, double StartTime);
	void StopRecording();
	int32 FindFreeSection(TConstArrayView<FBFTrailRibbon> Taken) const;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> PoseMesh;

	UPROPERTY(Transient)
	TObjectPtr<const UAnimMontage> Montage;

	TArray<FWindow> Windows;
	TArray<FRibbon> Ribbons;
	TOptional<FMoment> LastMoment;
	double Clock = 0.0;
	double LastWorldSeconds = -1.0;
	FDelegateHandle PoseFinalizedHandle;
};
