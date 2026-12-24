#include "Boss/BFBossAnimInstance.h"

#include "Animation/AnimMontage.h"
#include "Boss/BFBossMouth.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

void UBFBossAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	UpdateLookAt(DeltaSeconds);
	UpdateHitReaction(DeltaSeconds);
}

void UBFBossAnimInstance::NativePostEvaluateAnimation()
{
	Super::NativePostEvaluateAnimation();
	Swap(ShownMoves, HitReactionPose.Moves);
	HitReactionPose.Moves.Reset();
}

bool UBFBossAnimInstance::ConfigureHitReaction(const UBFBossHitReactionSettings& Settings)
{
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	const USkeletalMesh* MeshAsset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	if (MeshAsset)
	{
		HitReaction.Configure(Settings, *MeshAsset);
	}
	return MeshAsset != nullptr;
}

bool UBFBossAnimInstance::AddHitReaction(const UBFBossHitReactionSettings& Settings, const FBFBossHitReactionHit& Hit)
{
	if (!ConfigureHitReaction(Settings))
	{
		return false;
	}
	const FTransform& ToWorld = GetSkelMeshComponent()->GetComponentTransform();
	FBFBossHitReactionHit Local = Hit;
	Local.AttackerLocation = ToWorld.InverseTransformPosition(Hit.AttackerLocation);
	Local.ImpactPoint = ToWorld.InverseTransformPosition(Hit.ImpactPoint);
	Local.ImpactNormal = ToWorld.InverseTransformVectorNoScale(Hit.ImpactNormal);
	return HitReaction.AddHit(Local);
}

void UBFBossAnimInstance::SetHitReactionAttack(const UBFBossHitReactionSettings& Settings, const UBFBossAttackDefinition& Attack)
{
	if (ConfigureHitReaction(Settings))
	{
		HitReaction.SetAttack(Attack);
	}
}

void UBFBossAnimInstance::LetGoOfHitReaction()
{
	HitReaction.LetGo();
}

void UBFBossAnimInstance::ResetHitReaction()
{
	HitReaction.Reset();
}

void UBFBossAnimInstance::UpdateHitReaction(float DeltaSeconds)
{
	const UAnimMontage* Montage = HitReaction.GetAttackMontage();
	TOptional<FBFBossHitReactionMoment> Moment;
	if (const FAnimMontageInstance* Playing = Montage ? GetActiveInstanceForMontage(Montage) : nullptr)
	{
		const auto GetSection = [Montage](float Position)
		{
			FFloatInterval Section(0.f, 0.f);
			Montage->GetSectionStartAndEndTime(Montage->GetSectionIndexFromPosition(Position), Section.Min, Section.Max);
			return Section;
		};
		Moment.Emplace();
		Moment->Position = Playing->GetPosition();
		Moment->Start = BFBossHitReactionRules::StretchStart(Playing->GetPreviousPosition(), Playing->GetDeltaMoved(), Playing->GetPosition(), GetSection(Playing->GetPosition()).Min);
		Moment->BeforeJump = BFBossHitReactionRules::StretchBeforeJump(Playing->GetPreviousPosition(), Playing->GetDeltaMoved(), Playing->GetPosition(), GetSection(Playing->GetPreviousPosition()).Max);
		Moment->Rate = Playing->GetPlayRate() * Montage->RateScale;
		// A hit stop slows this frame but can end before the next one, so the next move counts the world's time.
		Moment->NextMove = GetWorld()->GetDeltaSeconds() * Moment->Rate;
	}
	HitReaction.Update(DeltaSeconds, Moment, HitReactionPose);
}

FTransform UBFBossAnimInstance::GetFlinchRemoval(FName BoneOrSocket) const
{
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	const USkeletalMesh* MeshAsset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	if (ShownMoves.IsEmpty() || !MeshAsset)
	{
		return FTransform::Identity;
	}
	const FReferenceSkeleton& Reference = MeshAsset->GetRefSkeleton();
	for (int32 Bone = Mesh->GetBoneIndex(Mesh->GetSocketBoneName(BoneOrSocket)); Bone != INDEX_NONE; Bone = Reference.GetParentIndex(Bone))
	{
		if (const FBFBossHitReactionMove* Move = ShownMoves.FindByPredicate([Bone](const FBFBossHitReactionMove& Other) { return Other.Bone == Bone; }))
		{
			const FTransform& ToWorld = Mesh->GetComponentTransform();
			return ToWorld.Inverse() * Move->Move.Inverse() * ToWorld;
		}
	}
	return FTransform::Identity;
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

void UBFBossAnimInstance::OpenLookAtWindow(const UBFBossLookAtSettings* Settings, float Alpha, EBFBossLookAtAim Aim)
{
	if (!Settings)
	{
		return;
	}
	WindowSettings = Settings;
	WindowAlpha = FMath::Clamp(Alpha, 0.f, 1.f);
	bWindowOpen = true;
	WindowAim = Aim;
	const AActor* Target = ResolveLookAtTarget();
	KeptPoint = Target ? TOptional<FVector>(Target->GetActorLocation()) : TOptional<FVector>();
}

void UBFBossAnimInstance::CloseLookAtWindow(const UBFBossLookAtSettings* Settings, EBFBossLookAtAim Aim)
{
	if (Settings == WindowSettings && Aim == WindowAim)
	{
		bWindowOpen = false;
	}
}

void UBFBossAnimInstance::SetEyes(float OpenAlpha, const FRotator& Look)
{
	EyesOpenAlpha = OpenAlpha;
	EyeLookRotation = Look;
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
	// The cheat's settings keep the look-at on everywhere; otherwise only an open attack window turns it on.
	const UBFBossLookAtSettings* Settings = LookAtSettings ? LookAtSettings.Get() : WindowSettings.Get();
	const bool bWanted = LookAtSettings || bWindowOpen;
	const EBFBossLookAtAim Aim = GetLookAtAim();
	const bool bKeepsAngles = Aim == EBFBossLookAtAim::KeepAngles;
	const TOptional<FVector> AimedAt = Aim == EBFBossLookAtAim::KeepPoint ? KeptPoint : Target ? TOptional<FVector>(Target->GetActorLocation()) : TOptional<FVector>();
	const bool bCanLook = bLookAtEnabled && bWanted && Settings && Mesh && Owner && (AimedAt.IsSet() || bKeepsAngles) && Owner->GetWorld() && Owner->GetWorld()->IsGameWorld();
	if (!Settings)
	{
		LookAtBlend = 0.f;
		LookAtAlpha = 0.f;
		return;
	}
	const float WantedAlpha = LookAtSettings ? 1.f : WindowAlpha;

	const FTransform ActorTransform = Owner ? Owner->GetActorTransform() : FTransform::Identity;
	// The mesh shows the last frame's flinch. The head aims from where the animation has it, or the gaze would chase the flinch.
	const FVector PivotWorld = Mesh && Mesh->GetBoneIndex(Settings->PivotBone) != INDEX_NONE
		? GetFlinchRemoval(Settings->PivotBone).TransformPosition(Mesh->GetBoneLocation(Settings->PivotBone)) : ActorTransform.GetLocation();
	const FVector PivotLocal = ActorTransform.InverseTransformPosition(PivotWorld);

	// While the look-at keeps its angles or lets go, the head keeps its last aim. Letting go moves only the weight, so the head
	// eases back to the clip instead of swinging to straight ahead.
	FBFBossLookAtAngles Desired = bKeepsAngles || LookAtBlend > 0.f ? CurrentAngles : FBFBossLookAtAngles();
	if (bCanLook && !bKeepsAngles)
	{
		FVector TargetWorld = AimedAt.GetValue() + Settings->TargetOffset;
		FVector Gap = FVector::ZeroVector;
		FVector Upper = FVector::ZeroVector;
		if (Settings->Mouth.IsSet() && BFBossMouth::DirectionsAtOpening(*Mesh, Settings->Mouth, Settings->MouthOpening.Quaternion(), Gap, Upper))
		{
			// The rig points the head's forward direction (the upper jaw) at the aim point. Turning the line to the target by the
			// angle from the gape to the upper jaw makes the gape the line that ends on the target.
			const FTransform WithoutFlinch = GetFlinchRemoval(Settings->Mouth.UpperJawBone);
			Gap = WithoutFlinch.TransformVectorNoScale(Gap);
			Upper = WithoutFlinch.TransformVectorNoScale(Upper);
			const FVector Origin = Mesh->DoesSocketExist(Settings->MouthOrigin)
				? GetFlinchRemoval(Settings->MouthOrigin).TransformPosition(Mesh->GetSocketLocation(Settings->MouthOrigin)) : PivotWorld;
			TargetWorld = PivotWorld + FQuat::FindBetweenNormals(Gap, Upper).RotateVector(TargetWorld - Origin);
		}
		const FVector TargetLocal = ActorTransform.InverseTransformPosition(TargetWorld);
		const FBFBossLookAtAngles ToTarget = BFBossLookAtRules::AnglesToTarget(PivotLocal, TargetLocal);
		TargetYaw = ToTarget.Yaw;
		TargetPitch = ToTarget.Pitch;
		Desired = BFBossLookAtRules::DesiredAngles(ToTarget, Settings->Limits);
	}

	CurrentAngles = BFBossLookAtRules::StepToward(CurrentAngles, Desired, Settings->FollowSpeedDegreesPerSecond, DeltaSeconds);
	LookAtYaw = CurrentAngles.Yaw;
	LookAtPitch = CurrentAngles.Pitch;
	const float BlendTarget = bCanLook ? 1.f : 0.f;
	const float Seconds = BFBossLookAtRules::BlendSeconds(LookAtBlend, BlendTarget, Settings->AlphaBlendSeconds, Settings->AlphaBlendOutSeconds);
	LookAtBlend = BFBossLookAtRules::StepAlpha(LookAtBlend, BlendTarget, Seconds, DeltaSeconds);
	LookAtAlpha = WantedAlpha * BFBossLookAtRules::EaseAlpha(LookAtBlend);

	const FVector AimLocal = BFBossLookAtRules::AimPoint(PivotLocal, CurrentAngles, Settings->AimDistance);
	LookAtTarget = Mesh ? Mesh->GetComponentTransform().InverseTransformPosition(ActorTransform.TransformPosition(AimLocal)) : AimLocal;

	const TArray<float> Weights = BFBossLookAtRules::SequentialWeights(Settings->ChainShares);
	float* const Slots[] = { &LookAtChainWeight0, &LookAtChainWeight1, &LookAtChainWeight2, &LookAtChainWeight3 };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Slots); ++Index)
	{
		*Slots[Index] = Weights.IsValidIndex(Index) ? Weights[Index] : 0.f;
	}
}
