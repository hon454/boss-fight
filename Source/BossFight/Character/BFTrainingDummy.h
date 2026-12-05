#pragma once

#include "Character/BFCharacterBase.h"
#include "Combat/BFTargetable.h"
#include "BFTrainingDummy.generated.h"

class UBFCombatAttributeSet;
class UStaticMeshComponent;

UCLASS()
class BOSSFIGHT_API ABFTrainingDummy : public ABFCharacterBase, public IBFTargetable
{
	GENERATED_BODY()

public:
	ABFTrainingDummy(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual TConstArrayView<FBFLockOnPoint> GetLockOnPoints() const override { return LockOnPoints; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On")
	TArray<FBFLockOnPoint> LockOnPoints;

private:
	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UBFCombatAttributeSet> CombatAttributes;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	TObjectPtr<UStaticMeshComponent> Body;
};
