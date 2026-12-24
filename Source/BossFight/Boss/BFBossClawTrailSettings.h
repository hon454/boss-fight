#pragma once

#include "Engine/DataAsset.h"
#include "BFBossClawTrailSettings.generated.h"

class UBFBossAttackDefinition;
class UMaterialInterface;
class USkeleton;

USTRUCT(BlueprintType)
struct FBFBossClaw
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Claw")
	FName Bone;

	// The claw's tip in the bone's space.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Claw", meta = (Units = "cm"))
	FVector TipOffset = FVector::ZeroVector;
};

USTRUCT(BlueprintType)
struct FBFBossClawPaw
{
	GENERATED_BODY()

	// A hit window whose shapes are on this bone strikes with this paw.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Paw")
	FName HitBone;

	// In order across the paw.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Paw")
	TArray<FBFBossClaw> Claws;
};

// The trail behind a boss's claws. The trail reads the attacks' hit windows and never changes them.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossClawTrailSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// The skeleton the bone names are checked against.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Claws")
	TObjectPtr<USkeleton> Skeleton;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Claws")
	TArray<FBFBossClawPaw> Paws;

	// The attacks that leave a trail.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Claws")
	TArray<TObjectPtr<const UBFBossAttackDefinition>> Attacks;

	// The trail is drawn while every claw of the paw is at least this fast.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Time", meta = (ClampMin = 0.0, Units = "cm/s"))
	float MinSpeed = 5000.f;

	// How long before the hit window opens the trail may start.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Time", meta = (ClampMin = 0.0, Units = "s"))
	float LeadSeconds = 0.1f;

	// How long a part of the trail stays after the claws have passed it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Time", meta = (ClampMin = 0.01, Units = "s"))
	float Lifetime = 0.2f;

	// Every claw has a sheet of its own that reaches this far from its tip, across the paw toward the first claw. The material's mask is
	// drawn for this value.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = 1.0, Units = "cm"))
	float ClawSheetWidth = 70.f;

	// How far a claw's sheet reaches past its tip. The material's mask is drawn for this value.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = 0.0, Units = "cm"))
	float SheetMargin = 10.f;

	// The claws travel at most this far between two edges of the trail.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shape", meta = (ClampMin = 10.0, Units = "cm"))
	float MaxStepDistance = 50.f;

	// Translucent material for a mesh: vertex color is the trail color and strength, UV U is age (0 newest, 1 gone), UV V runs across
	// a sheet (0 on the side of the first claw). The vertex tangent is the way the claws went.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
	TObjectPtr<UMaterialInterface> Material;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Look")
	FLinearColor Color = FLinearColor(0.55f, 0.52f, 0.46f, 0.45f);

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
