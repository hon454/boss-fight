#pragma once

#include "Combat/BFHitDetectionRules.h"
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
	void SetSubdivision(float InSubdivisionDistance, int32 InMaxSubdivisions);

	void BeginHitWindow(const UAnimMontage* Montage, float WindowStart, float WindowEnd);
	void EndHitWindow(const UAnimMontage* Montage, float WindowStart);
	void StopHitWindow();

	bool IsHitWindowActive() const { return ActiveWindow.IsSet(); }
	int32 GetHitActorCount() const { return HitActors.Num(); }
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
	};

	USkeletalMeshComponent* GetPoseMesh() const;
	TOptional<FSample> TakeSample() const;
	TOptional<FTransform> SampleClipBoneTransform(const UAnimMontage& Montage, float Position) const;
	void OnPoseFinalized();
	void SweepBetween(const FSample& Previous, const FSample& Current);
	void HandleNewHit(const FHitResult& Hit);
	void UnbindPoseMesh();

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Transient, Category = "Hit Sweep", meta = (AllowPrivateAccess = true))
	TArray<FBFHitSweepRecord> LastHitWindowSweeps;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> BoundPoseMesh;

	FBFWeaponSweepShape Shape;
	float SubdivisionDistance = 0.f;
	int32 MaxSubdivisions = 1;
	TArray<int32> WeaponBoneChain;
	TOptional<FWindow> ActiveWindow;
	TOptional<FSample> PreviousSample;
	TSet<TObjectKey<AActor>> HitActors;
	FDelegateHandle PoseFinalizedHandle;
};
