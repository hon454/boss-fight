#include "Boss/BFBossAnimInstance.h"

#include "Boss/BFBossLookAtSettings.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void UBFBossAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	UpdateLookAt(DeltaSeconds);
}

void UBFBossAnimInstance::SetLookAtTarget(AActor* Target)
{
	ExplicitTarget = Target;
}

void UBFBossAnimInstance::SetLookAtEnabled(bool bEnabled)
{
	bLookAtEnabled = bEnabled;
}

void UBFBossAnimInstance::SetLookAtSettings(const UBFBossLookAtSettings* Settings)
{
	LookAtSettings = Settings;
}

AActor* UBFBossAnimInstance::ResolveLookAtTarget() const
{
	if (ExplicitTarget.IsValid())
	{
		return ExplicitTarget.Get();
	}
	const UWorld* World = GetWorld();
	const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	return Controller ? Controller->GetPawn() : nullptr;
}

void UBFBossAnimInstance::UpdateLookAt(float DeltaSeconds)
{
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	const AActor* Owner = GetOwningActor();
	const AActor* Target = ResolveLookAtTarget();
	const bool bCanLook = bLookAtEnabled && LookAtSettings && Mesh && Owner && Target && Owner->GetWorld() && Owner->GetWorld()->IsGameWorld();
	if (!LookAtSettings)
	{
		LookAtAlpha = 0.f;
		return;
	}

	const FTransform ActorTransform = Owner ? Owner->GetActorTransform() : FTransform::Identity;
	const FVector PivotWorld = Mesh && Mesh->GetBoneIndex(LookAtSettings->PivotBone) != INDEX_NONE ? Mesh->GetBoneLocation(LookAtSettings->PivotBone) : ActorTransform.GetLocation();
	const FVector PivotLocal = ActorTransform.InverseTransformPosition(PivotWorld);

	FBFBossLookAtAngles Desired;
	if (bCanLook)
	{
		const FVector TargetLocal = ActorTransform.InverseTransformPosition(Target->GetActorLocation() + LookAtSettings->TargetOffset);
		const FBFBossLookAtAngles ToTarget = BFBossLookAtRules::AnglesToTarget(PivotLocal, TargetLocal);
		TargetYaw = ToTarget.Yaw;
		TargetPitch = ToTarget.Pitch;
		Desired = BFBossLookAtRules::DesiredAngles(ToTarget, LookAtSettings->Limits);
	}

	CurrentAngles = BFBossLookAtRules::StepToward(CurrentAngles, Desired, LookAtSettings->FollowSpeedDegreesPerSecond, DeltaSeconds);
	LookAtYaw = CurrentAngles.Yaw;
	LookAtPitch = CurrentAngles.Pitch;
	LookAtAlpha = BFBossLookAtRules::StepAlpha(LookAtAlpha, bCanLook ? 1.f : 0.f, LookAtSettings->AlphaBlendSeconds, DeltaSeconds);

	const FVector AimLocal = BFBossLookAtRules::AimPoint(PivotLocal, CurrentAngles, LookAtSettings->AimDistance);
	LookAtTarget = Mesh ? Mesh->GetComponentTransform().InverseTransformPosition(ActorTransform.TransformPosition(AimLocal)) : AimLocal;

	const TArray<float> Weights = BFBossLookAtRules::SequentialWeights(LookAtSettings->ChainShares);
	float* const Slots[] = { &LookAtChainWeight0, &LookAtChainWeight1, &LookAtChainWeight2, &LookAtChainWeight3 };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Slots); ++Index)
	{
		*Slots[Index] = Weights.IsValidIndex(Index) ? Weights[Index] : 0.f;
	}
}
