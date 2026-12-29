#pragma once

#include "Combat/BFLockOnTargeting.h"
#include "Components/ActorComponent.h"
#include "BFLockOnComponent.generated.h"

class APlayerController;
struct FGameplayTag;
class UBFLockOnSettings;

UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFLockOnComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFLockOnComponent();

	void ToggleLockOn();
	// Makes no sound.
	void ClearLockOn();
	void AddSwitchStickInput(float StickX);
	void AddSwitchMouseYaw(float YawDegrees);

	// Held, the lock-on stays as it is: it does not turn the control yaw and does not break. While another camera shows, the point's place
	// on the screen says nothing about where the player should look.
	void SetYawHeld(bool bHeld) { bYawHeld = bHeld; }

	bool IsLockedOn() const { return bLocked && Target.IsValid(); }
	AActor* GetTarget() const { return Target.Get(); }
	FName GetPointName() const { return PointName; }
	TOptional<FVector> GetPointLocation() const;
	TOptional<float> GetFacingYaw() const;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Lock-On")
	TObjectPtr<const UBFLockOnSettings> Settings;

private:
	struct FCandidatePoints
	{
		TArray<TPair<AActor*, FName>> Points;
		TArray<FVector> Locations;
	};

	bool TryAcquire();
	FCandidatePoints GatherCandidatePoints();
	void HandleSwitchInput(const FBFLockOnSwitchInputResult& Result, const TCHAR* Source);
	void SwitchPoint(EBFLockOnSwitchDirection Direction, const TCHAR* Source);
	void LockTo(AActor* NewTarget, FName NewPointName);
	void ReleaseLockOn();
	void SetLockOnTag(bool bLockedOn) const;
	void ExecuteCue(const FGameplayTag& CueTag) const;
	APlayerController* GetOwningPlayerController() const;
	static TOptional<double> GetPointScreenX(const APlayerController& PlayerController, const FVector& PointLocation);

	TWeakObjectPtr<AActor> Target;
	FName PointName;
	bool bLocked = false;
	bool bYawHeld = false;
	float ControlYawRate = 0.f;
	FBFLockOnSwitchInputState SwitchInput;
	mutable TSet<TPair<FObjectKey, FName>> WarnedMissingBones;
};
