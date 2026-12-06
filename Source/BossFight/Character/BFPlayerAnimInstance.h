#pragma once

#include "Animation/AnimInstance.h"
#include "BFPlayerAnimInstance.generated.h"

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
	bool bIsStrafing = false;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float LockOnClipDirection = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Locomotion")
	float OrientationWarpAngle = 0.f;

private:
	void UpdateLockOnStrafeClip(const APawn* Pawn);
};
