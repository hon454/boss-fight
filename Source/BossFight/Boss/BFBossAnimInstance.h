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
	// Settings set here (the look-at cheat) keep the look-at on everywhere and win over a window.
	void SetLookAtSettings(const UBFBossLookAtSettings* Settings);
	// An attack's look-at window (UBFAnimNotifyState_BossLookAt): the head aims at the target with Settings, blended up to Alpha,
	// until the window closes and the aim blends back out.
	void OpenLookAtWindow(const UBFBossLookAtSettings* Settings, float Alpha);
	void CloseLookAtWindow(const UBFBossLookAtSettings* Settings);
	bool IsLookAtWindowOpen() const { return bWindowOpen; }
	const UBFBossLookAtSettings* GetLookAtSettings() const { return LookAtSettings; }

	// The eyes of a clip with shut eyes: 0 leaves the clip's eyelids, 1 opens them. Look turns both eyeballs in their bone's own space.
	void SetEyes(float OpenAlpha, const FRotator& Look);

	UPROPERTY(BlueprintReadOnly, Category = "Eyes")
	float EyesOpenAlpha = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Eyes")
	FRotator EyeLookRotation = FRotator::ZeroRotator;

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

	UPROPERTY(Transient)
	TObjectPtr<const UBFBossLookAtSettings> WindowSettings;

	TWeakObjectPtr<AActor> ExplicitTarget;
	float WindowAlpha = 0.f;
	bool bWindowOpen = false;
	FBFBossLookAtAngles CurrentAngles;
	// The look-at weight before easing; LookAtAlpha is this eased.
	float LookAtBlend = 0.f;
	bool bLookAtEnabled = true;
};
