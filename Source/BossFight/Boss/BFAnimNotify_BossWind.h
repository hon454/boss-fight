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

	// The wind starts at this bone. Without a bone it starts at the mesh's origin.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Wind")
	FName Bone;
};
