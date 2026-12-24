#pragma once

#include "Combat/BFBoneSweepRules.h"
#include "Combat/BFBoneSweepShape.h"
#include "Combat/BFHitDetectionRules.h"
#include "Combat/BFShockwave.h"
#include "Combat/BFWeaponDefinition.h"
#include "Components/ActorComponent.h"
#include "UObject/ObjectKey.h"
#include "BFHitSweepComponent.generated.h"

class UAnimMontage;
class USkeletalMeshComponent;

USTRUCT(BlueprintType)
struct FBFHitSweepRecord
{
	GENERATED_BODY()

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hit Sweep")
	FVector Start = FVector::ZeroVector;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hit Sweep")
	FVector End = FVector::ZeroVector;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hit Sweep")
	FRotator Rotation = FRotator::ZeroRotator;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hit Sweep")
	float Radius = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hit Sweep")
	float HalfHeight = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hit Sweep")
	float StartPosition = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hit Sweep")
	float EndPosition = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hit Sweep")
	int64 Frame = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hit Sweep")
	TArray<TObjectPtr<AActor>> HitActors;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Hit Sweep")
	TArray<FVector> HitPoints;
};

UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFHitSweepComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFHitSweepComponent();

	void SetWeapon(USkeletalMeshComponent* InWeaponMesh, const FBFWeaponSweepShape& InShape);
	// WindowShapes holds one list per hit window opened after this call, in order (BFBoneSweepRules::SelectWindowShapes).
	// The shockwave is swept along with the shapes and hits in the same windows.
	void SetBoneShapes(USkeletalMeshComponent* InBodyMesh, TConstArrayView<FBFBoneSweepShape> InShapes, TConstArrayView<FBFBoneSweepShapeList> InWindowShapes = {},
		const FBFShockwave& InShockwave = FBFShockwave());
	void SetSubdivision(float InSubdivisionDistance, int32 InMaxSubdivisions);

	void BeginHitWindow(const UAnimMontage* Montage, float WindowStart, float WindowEnd);
	void EndHitWindow(const UAnimMontage* Montage, float WindowStart);
	void StopHitWindow();

	bool IsHitWindowActive() const { return ActiveWindow.IsSet(); }
	int32 GetHitActorCount() const { return HitActors.Num(); }
	// Goes up by one each time a hit window opens, so a listener can tell one window's hits from the next.
	int32 GetHitWindowSerial() const { return HitWindowSerial; }
	TConstArrayView<FBFHitSweepRecord> GetLastHitWindowSweeps() const { return LastHitWindowSweeps; }

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FWindow
	{
		TWeakObjectPtr<const UAnimMontage> Montage;
		float Start = 0.f;
		float End = 0.f;
	};

	struct FSample
	{
		TWeakObjectPtr<const UAnimMontage> Montage;
		float Position = 0.f;
		FTransform Weapon;
		FTransform Mesh;
		TArray<FBFBoneSweepSegment> Segments;
	};

	USkeletalMeshComponent* GetPoseMesh() const;
	TOptional<FSample> TakeSample() const;
	TOptional<FTransform> SampleClipBoneTransform(const UAnimMontage& Montage, float Position) const;
	void OnPoseFinalized();
	void SweepBetween(const FSample& Previous, const FSample& Current);
	bool IsBoneMode() const { return BodyMesh != nullptr; }
	void BindPoseMesh();
	void ApplyBoneShapes(TConstArrayView<FBFBoneSweepShape> InShapes);
	TArray<FBFBoneSweepSegment> GetBoneSegments(TFunctionRef<FTransform(int32 MeshBone)> BoneTransform) const;
	TOptional<TArray<FBFBoneSweepSegment>> SampleClipSegments(const UAnimMontage& Montage, float Position, const FTransform& Mesh) const;
	// Sweeps the part of the way between the samples that lies in Positions.
	void SweepBonesBetween(const FSample& Previous, const FSample& Current, const FFloatInterval& Positions);
	void SweepShockwave(const FSample& Previous, const FSample& Current);
	TArray<FHitResult> SweepCapsule(const FVector& Start, const FVector& End, const FQuat& Rotation, const FCollisionShape& Capsule, const FFloatInterval& Positions);
	void HandleNewHit(const FHitResult& Hit, bool bShockwave = false);
	void UnbindPoseMesh();

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Hit Sweep", meta = (AllowPrivateAccess = true))
	TArray<FBFHitSweepRecord> LastHitWindowSweeps;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> BoundPoseMesh;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> BodyMesh;

	TArray<FBFBoneSweepShape> BoneShapes;
	TArray<FBFBoneSweepShape> DefaultBoneShapes;
	TArray<FBFBoneSweepShapeList> WindowBoneShapes;
	int32 WindowShapeBaseSerial = 0;
	TArray<int32> BoneShapeIndices;
	TArray<int32> BoneShapeEndIndices;
	TArray<int32> BoneShapeChain;

	FBFShockwave Shockwave;
	TOptional<FVector> ShockwavePlace;
	FBFWeaponSweepShape Shape;
	float SubdivisionDistance = 0.f;
	int32 MaxSubdivisions = 1;
	TArray<int32> WeaponBoneChain;
	TOptional<FWindow> ActiveWindow;
	TOptional<FSample> PreviousSample;
	TSet<TObjectKey<AActor>> HitActors;
	int32 HitWindowSerial = 0;
	FDelegateHandle PoseFinalizedHandle;
};
