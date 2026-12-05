#pragma once

#include "Components/ActorComponent.h"
#include "BFLockOnComponent.generated.h"

class APlayerController;
class UBFLockOnSettings;

UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFLockOnComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFLockOnComponent();

	void ToggleLockOn();
	void ClearLockOn();

	bool IsLockedOn() const { return bLocked && Target.IsValid(); }
	AActor* GetTarget() const { return Target.Get(); }
	FName GetPointName() const { return PointName; }

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On")
	TObjectPtr<const UBFLockOnSettings> Settings;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool TryAcquire();
	void SetLockOnTag(bool bLockedOn) const;
	APlayerController* GetOwningPlayerController() const;

	TWeakObjectPtr<AActor> Target;
	FName PointName;
	bool bLocked = false;
};
