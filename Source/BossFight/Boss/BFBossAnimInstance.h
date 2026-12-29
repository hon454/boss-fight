#pragma once

#include "Animation/AnimExecutionContext.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimNodeReference.h"
#include "Boss/BFBossCameraFadeRules.h"
#include "Boss/BFBossHitReaction.h"
#include "Boss/BFBossLookAtRules.h"
#include "Boss/BFBossLookAtSettings.h"
#include "BFBossAnimInstance.generated.h"

class UBFBossCameraFadeSettings;
class UBFBossWatchSettings;

UCLASS()
class BOSSFIGHT_API UBFBossAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	virtual void NativePostEvaluateAnimation() override;

	void SetLookAtTarget(AActor* Target);
	void SetLookAtEnabled(bool bEnabled);
	// Settings set here (the look-at cheat) keep the look-at on everywhere and win over a window.
	void SetLookAtSettings(const UBFBossLookAtSettings* Settings);
	// An attack's look-at window (UBFAnimNotifyState_BossLookAt): the head aims with Settings at what Aim says, blended up to Alpha,
	// until the window closes and the aim blends back out.
	void OpenLookAtWindow(const UBFBossLookAtSettings* Settings, float Alpha, EBFBossLookAtAim Aim = EBFBossLookAtAim::FollowTarget);
	// Closes only the window that was opened with the same values. Where two windows meet, the engine opens the next one a frame
	// before it closes the last one.
	void CloseLookAtWindow(const UBFBossLookAtSettings* Settings, EBFBossLookAtAim Aim = EBFBossLookAtAim::FollowTarget);
	bool IsLookAtWindowOpen() const { return bWindowOpen; }
	const UBFBossLookAtSettings* GetLookAtSettings() const { return LookAtSettings; }

	// The eyes of a clip with shut eyes: 0 leaves the clip's eyelids, 1 opens them. Look turns both eyeballs in their bone's own space.
	void SetEyes(float OpenAlpha, const FRotator& Look);

	// Makes the part that Hit struck flinch. Hit is in world space. False when no part flinches.
	bool AddHitReaction(const UBFBossHitReactionSettings& Settings, const FBFBossHitReactionHit& Hit);
	// Names the attack that starts, so the parts it hits or breathes fire with hold still in time.
	void SetHitReactionAttack(const UBFBossHitReactionSettings& Settings, const UBFBossAttackDefinition& Attack);
	// Fades the flinches out and takes no more hits, until the reset.
	void LetGoOfHitReaction();
	void ResetHitReaction();
	// Also finds a montage that blends out. Empty when the montage is not in the pose.
	TOptional<float> FindMontagePosition(const UAnimMontage* Montage) const;

	bool IsHitReacting() const { return HitReaction.IsReacting(); }
	// Turns a place that rides on the bone or socket, in world space, into the one it has in the animation without the flinch.
	FTransform GetFlinchRemoval(FName BoneOrSocket) const;
	// For the anim nodes.
	FBFBossHitReactionPose& GetHitReactionPose() { return HitReactionPose; }

	// The attack clips end on the first pose of the standing clip, and the slot holds its time still while a montage covers it.
	UFUNCTION(BlueprintCallable, Category = "Stand", meta = (BlueprintThreadSafe))
	void OnStandBecomeRelevant(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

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
	float LookAtSidewaysTurn0 = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	float LookAtSidewaysTurn1 = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	float LookAtSidewaysTurn2 = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Look At")
	float LookAtNeckLift = 0.f;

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
	bool CanWatchTarget() const;
	FBFBossLookAtChoice ChooseLookAt(const AActor* Target) const;
	FBFBossLookAtAngles FindDesiredLookAt(const UBFBossLookAtSettings& Settings, const FVector& Point, const FTransform& ActorTransform, const FVector& PivotWorld);
	void UpdateLookAt(float DeltaSeconds);
	void UpdateHitReaction(float DeltaSeconds);
	void UpdateCameraFade(float DeltaSeconds);
	bool ConfigureHitReaction(const UBFBossHitReactionSettings& Settings);

	UPROPERTY(EditDefaultsOnly, Category = "Look At")
	TObjectPtr<const UBFBossLookAtSettings> LookAtSettings;

	// Empty keeps the head on the clip between attacks and after their follow-through.
	UPROPERTY(EditDefaultsOnly, Category = "Look At")
	TObjectPtr<const UBFBossWatchSettings> WatchSettings;

	// Empty keeps the head, the neck and the torso drawn, however close the camera is.
	UPROPERTY(EditDefaultsOnly, Category = "Camera Fade")
	TObjectPtr<const UBFBossCameraFadeSettings> CameraFadeSettings;

	UPROPERTY(Transient)
	TObjectPtr<const UBFBossLookAtSettings> WindowSettings;

	// The settings that turned the head last. The head lets go by them.
	UPROPERTY(Transient)
	TObjectPtr<const UBFBossLookAtSettings> ShownSettings;

	TWeakObjectPtr<AActor> ExplicitTarget;
	float WindowAlpha = 0.f;
	bool bWindowOpen = false;
	EBFBossLookAtAim WindowAim = EBFBossLookAtAim::FollowTarget;
	TOptional<FVector> KeptPoint;
	float KeptPitch = 0.f;
	FBFBossLookAtMotion LookAtMotion;
	bool bLookAtEnabled = true;

	FBFBossCameraFade CameraFade;

	FBFBossHitReaction HitReaction;
	FBFBossHitReactionPose HitReactionPose;
	// The moves in the pose the mesh shows now. The nodes write those of the next pose while the graph runs.
	TArray<FBFBossHitReactionMove> ShownMoves;
};
