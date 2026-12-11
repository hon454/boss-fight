#pragma once

#include "Character/BFCharacterBase.h"
#include "Combat/BFTargetable.h"
#include "BFTrainingDummy.generated.h"

class UBFCombatAttributeSet;
class UBFLockOnPointSet;
class UStaticMeshComponent;
struct FOnAttributeChangeData;

UCLASS()
class BOSSFIGHT_API ABFTrainingDummy : public ABFCharacterBase, public IBFTargetable
{
	GENERATED_BODY()

public:
	ABFTrainingDummy(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual TConstArrayView<FBFLockOnPoint> GetLockOnPoints() const override;
	virtual USceneComponent* GetHitShakeComponent() const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On")
	TObjectPtr<const UBFLockOnPointSet> LockOnPoints;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vigor", meta = (ClampMin = 0.0, Units = "s"))
	float HPRefillDelaySeconds = 0.f;

protected:
	virtual void BeginPlay() override;

private:
	void OnHPChanged(const FOnAttributeChangeData& Data);
	void RefillHP();

	FTimerHandle HPRefillTimer;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UBFCombatAttributeSet> CombatAttributes;

	UPROPERTY(VisibleAnywhere, Category = "Body")
	TObjectPtr<UStaticMeshComponent> Body;
};
