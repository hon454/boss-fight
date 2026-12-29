#pragma once

#include "Animation/AnimNotifies/AnimNotify.h"
#include "Boss/BFBossWind.h"
#include "BFAnimNotify_BossWind.generated.h"

// The mesh's owner blows a wind here.
UCLASS(meta = (DisplayName = "BF Boss Wind"))
class BOSSFIGHT_API UBFAnimNotify_BossWind : public UAnimNotify
{
	GENERATED_BODY()

public:
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind")
	EBFBossWind Kind = EBFBossWind::WingBeat;

	// The wind comes from the middle of these bones. Without bones it comes from the mesh's origin, which is on the floor.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind")
	TArray<FName> Bones;

	// The wind weakens with this bone's height over the floor. Beating wings are high also while the dragon stands. Without it the height is that of
	// the middle.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind")
	FName HeightBone;
};
