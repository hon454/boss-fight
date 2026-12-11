#pragma once

#include "Animation/AnimInstance.h"
#include "Boss/BFBossLookAtRules.h"
#include "BFBossAnimInstance.generated.h"

class UBFBossLookAtSettings;

UCLASS()
class BOSSFIGHT_API UBFBossAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	void SetLookAtTarget(AActor* Target);
	void SetLookAtEnabled(bool bEnabled);
	void SetLookAtSettings(const UBFBossLookAtSettings* Settings);
	const UBFBossLookAtSettings* GetLookAtSettings() const { return LookAtSettings; }

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	FVector LookAtTarget = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	float LookAtAlpha = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	float LookAtChainWeight0 = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	float LookAtChainWeight1 = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	float LookAtChainWeight2 = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	float LookAtChainWeight3 = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	float LookAtYaw = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	float LookAtPitch = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	float TargetYaw = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	float TargetPitch = 0.f;

private:
	AActor* ResolveLookAtTarget() const;
	void UpdateLookAt(float DeltaSeconds);

	UPROPERTY(EditDefaultsOnly, Category = "Look At")
	TObjectPtr<const UBFBossLookAtSettings> LookAtSettings;

	TWeakObjectPtr<AActor> ExplicitTarget;
	FBFBossLookAtAngles CurrentAngles;
	bool bLookAtEnabled = true;
};
