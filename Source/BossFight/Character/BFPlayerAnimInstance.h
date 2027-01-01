#pragma once

#include "Animation/AnimInstance.h"
#include "Animation/AnimNodeReference.h"
#include "Animation/AnimExecutionContext.h"
#include "BFPlayerAnimInstance.generated.h"

class UAbilitySystemComponent;
class UAnimSequence;
class UAnimSequenceBase;

UCLASS()
class BOSSFIGHT_API UBFPlayerAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UBFPlayerAnimInstance();

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float GroundSpeed = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float Direction = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bIsLockedOn = false;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bIsSprinting = false;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bIsDodging = false;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bIsStrafing = false;

	// The share of the turn in place clip in the locked-on pose.
	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float TurnInPlaceWeight = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float TurnInPlaceTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Guard")
	bool bGuardRaised = false;

	UPROPERTY(BlueprintReadOnly, Category = "Guard")
	bool bGuardLowered = true;

	UPROPERTY(BlueprintReadOnly, Category = "Flask")
	bool bFlaskChaining = false;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float LockOnClipDirection = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float OrientationWarpAngle = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bShouldEnterMove = false;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bShouldEnterIdle = true;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bShouldEnterStop = false;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bShouldLeaveStop = false;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bHasMoveIntent = false;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	FName LocomotionStateName;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float AppliedMoveStartPosition = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float StopDistanceRemaining = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	bool bStopClipFinished = false;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "Locomotion")
	TObjectPtr<const UAnimSequenceBase> AppliedStopClip;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float AppliedStopTime = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	int32 MoveEntryCount = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	int32 StopEntryCount = 0;

	UFUNCTION(BlueprintCallable, Category = "Locomotion", meta = (BlueprintThreadSafe))
	void OnMoveBecomeRelevant(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	UFUNCTION(BlueprintCallable, Category = "Locomotion", meta = (BlueprintThreadSafe))
	void OnStopBecomeRelevant(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	UFUNCTION(BlueprintCallable, Category = "Locomotion", meta = (BlueprintThreadSafe))
	void OnStopUpdate(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

	UFUNCTION(BlueprintCallable, Category = "Locomotion", meta = (BlueprintThreadSafe))
	void OnTurnInPlaceUpdate(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

private:
	void UpdateFlaskMotion(const UAbilitySystemComponent* ASC);
	void UpdateLockOnStrafeClip(const APawn* Pawn);
	void UpdateTurnInPlace(const APawn* Pawn, float DeltaSeconds);
	void UpdateLocomotionState(const APawn* Pawn);

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> StopClip;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> TurnInPlaceClip;

	bool bTurningInPlace = false;
	bool bTurnInPlaceStarted = false;
	float MoveStartPosition = 0.f;
	float StopToIdleBlendSeconds = 0.f;
};
