#include "Boss/BFBossAnimInstance.h"

#include "Animation/AnimMontage.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCameraFadeSettings.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossMouth.h"
#include "Boss/BFBossWatchSettings.h"
#include "Camera/CameraActor.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/BFBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "SequencePlayerLibrary.h"

void UBFBossAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	UpdateLookAt(DeltaSeconds);
	UpdateHitReaction(DeltaSeconds);
	UpdateCameraFade(DeltaSeconds);
}

void UBFBossAnimInstance::NativePostEvaluateAnimation()
{
	Super::NativePostEvaluateAnimation();
	Swap(ShownMoves, HitReactionPose.Moves);
	HitReactionPose.Moves.Reset();
}

void UBFBossAnimInstance::OnStandBecomeRelevant(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	EAnimNodeReferenceConversionResult Result;
	const FSequencePlayerReference Player = USequencePlayerLibrary::ConvertToSequencePlayer(Node, Result);
	if (Result == EAnimNodeReferenceConversionResult::Succeeded)
	{
		USequencePlayerLibrary::SetAccumulatedTime(Player, 0.f);
	}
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

void UBFBossAnimInstance::UpdateCameraFade(float DeltaSeconds)
{
	USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	const UWorld* World = GetWorld();
	const APlayerController* Controller = World && World->IsGameWorld() ? World->GetFirstPlayerController() : nullptr;
	if (!CameraFadeSettings || !Mesh || !Controller || !Controller->PlayerCameraManager)
	{
		return;
	}
	const UBFBossCameraFadeSettings& Settings = *CameraFadeSettings;
	const FBFBossCameraFade Shown = CameraFade;
	// A cutscene looks through a placed camera and frames the head on purpose. In play the view target is the game's camera actor.
	if (Cast<ACameraActor>(Controller->GetViewTarget()))
	{
		CameraFade = FBFBossCameraFade();
	}
	else
	{
		const FVector Camera = Controller->PlayerCameraManager->GetCameraLocation();
		const auto DistanceTo = [Mesh, &Camera](TConstArrayView<FBFBossCameraFadeBone> Bones)
		{
			TArray<FSphere, TInlineAllocator<8>> Tube;
			for (const FBFBossCameraFadeBone& Point : Bones)
			{
				if (Mesh->DoesSocketExist(Point.Bone))
				{
					Tube.Emplace(Mesh->GetSocketLocation(Point.Bone), Point.Radius);
				}
			}
			return BFBossCameraFadeRules::DistanceToTube(Tube, Camera);
		};
		FBFBossCameraFadeParams Params;
		Params.Head = { Settings.HideDistance, Settings.ShowDistance };
		Params.HeadTimes = { Settings.HideSeconds, Settings.ShowSeconds };
		Params.TorsoByTorso = { Settings.TorsoHideDistance, Settings.TorsoShowDistance };
		Params.TorsoByHead = { Settings.TorsoHideDistanceToHead, Settings.TorsoShowDistanceToHead };
		Params.InsideTorso = { Settings.InsideTorsoHideDistance, Settings.InsideTorsoShowDistance };
		Params.TorsoTimes = { Settings.TorsoHideSeconds, Settings.TorsoShowSeconds };
		CameraFade = BFBossCameraFadeRules::Advance(CameraFade, DistanceTo(Settings.Bones), DistanceTo(Settings.TorsoBones), Params, DeltaSeconds);
	}
	const auto Write = [Mesh](FName Parameter, float Value, float ShownValue)
	{
		if (Value != ShownValue)
		{
			Mesh->SetScalarParameterForCustomPrimitiveData(Parameter, Value);
		}
	};
	Write(Settings.HiddenParameter, CameraFade.HeadHidden, Shown.HeadHidden);
	Write(Settings.TorsoHiddenParameter, CameraFade.TorsoHidden, Shown.TorsoHidden);
	Write(Settings.InsideTorsoParameter, CameraFade.InsideTorso, Shown.InsideTorso);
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
	KeptPitch = LookAtMotion.Angles.Pitch;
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

bool UBFBossAnimInstance::CanWatchTarget() const
{
	const ABFBossCharacter* Boss = Cast<ABFBossCharacter>(GetOwningActor());
	if (!Boss)
	{
		return false;
	}
	const UBFBossCombatComponent& Combat = *Boss->GetCombat();
	const UBFBossAttackDefinition* Attack = Combat.GetCurrentAttack();
	if (!Attack)
	{
		return Combat.CanWatchTarget();
	}
	return Combat.CanWatchTargetInAttack()
		&& BFBossLookAtRules::WatchesInAttack(Attack->bWatchAfterFollowThrough, FindMontagePosition(Attack->Montage), Attack->FollowThroughEnd);
}

TOptional<float> UBFBossAnimInstance::FindMontagePosition(const UAnimMontage* Montage) const
{
	// Montage_GetPosition does not see a montage that blends out, and the attack ends only after that blend. In the frame the blend is over the
	// montage is gone and the attack still runs.
	const int32 Newest = MontageInstances.FindLastByPredicate([Montage](const FAnimMontageInstance* Instance) { return Instance && Instance->Montage == Montage; });
	return Newest == INDEX_NONE ? TOptional<float>() : MontageInstances[Newest]->GetPosition();
}

FBFBossLookAtChoice UBFBossAnimInstance::ChooseLookAt(const AActor* Target) const
{
	const UWorld* World = GetWorld();
	if (!bLookAtEnabled || !World || !World->IsGameWorld())
	{
		return {};
	}
	FBFBossLookAtOptions Options;
	Options.bForced = LookAtSettings != nullptr;
	Options.bWindowOpen = bWindowOpen;
	Options.bWatching = WatchSettings && CanWatchTarget();
	Options.WindowAim = WindowAim;
	Options.KeptPoint = KeptPoint;
	Options.KeptPitch = KeptPitch;
	Options.TargetPoint = Target ? TOptional<FVector>(Target->GetActorLocation()) : TOptional<FVector>();
	return BFBossLookAtRules::ChooseAim(Options);
}

FBFBossLookAtAngles UBFBossAnimInstance::FindDesiredLookAt(const UBFBossLookAtSettings& Settings, const FVector& Point, const FTransform& ActorTransform, const FVector& PivotWorld)
{
	const USkeletalMeshComponent& Mesh = *GetSkelMeshComponent();
	FVector Origin = PivotWorld;
	FQuat MouthToHead = FQuat::Identity;
	FVector Gap = FVector::ZeroVector;
	FVector Upper = FVector::ZeroVector;
	if (Settings.Mouth.IsSet() && BFBossMouth::DirectionsAtOpening(Mesh, Settings.Mouth, Settings.MouthOpening.Quaternion(), Gap, Upper))
	{
		// The rig points the head's forward direction (the upper jaw) at the aim point. Turning the line to the target by the
		// angle from the gape to the upper jaw makes the gape the line that ends on the target.
		const FTransform WithoutFlinch = GetFlinchRemoval(Settings.Mouth.UpperJawBone);
		Gap = WithoutFlinch.TransformVectorNoScale(Gap);
		Upper = WithoutFlinch.TransformVectorNoScale(Upper);
		if (Mesh.DoesSocketExist(Settings.MouthOrigin))
		{
			Origin = GetFlinchRemoval(Settings.MouthOrigin).TransformPosition(Mesh.GetSocketLocation(Settings.MouthOrigin));
		}
		MouthToHead = FQuat::FindBetweenNormals(Gap, Upper);
	}
	const FVector Direction = BFBossLookAtRules::AimDirection(ActorTransform.InverseTransformPosition(Origin),
		ActorTransform.InverseTransformPosition(Point + Settings.TargetOffset), Settings.Nearest);
	const FVector TargetWorld = PivotWorld + MouthToHead.RotateVector(ActorTransform.TransformVector(Direction));
	const FVector PivotLocal = ActorTransform.InverseTransformPosition(PivotWorld);
	const FVector TargetLocal = ActorTransform.InverseTransformPosition(TargetWorld);
	const FBFBossLookAtAngles ToTarget = BFBossLookAtRules::AnglesToTarget(PivotLocal, TargetLocal);
	TargetYaw = ToTarget.Yaw;
	TargetPitch = ToTarget.Pitch;
	if (const UBFBossWatchSettings* Watch = Cast<UBFBossWatchSettings>(&Settings))
	{
		return BFBossLookAtRules::WatchAngles(PivotLocal, TargetLocal, LookAtMotion, Watch->GetSteadyPoint(), Settings.Limits);
	}
	return BFBossLookAtRules::DesiredAngles(ToTarget, Settings.Limits);
}

void UBFBossAnimInstance::UpdateLookAt(float DeltaSeconds)
{
	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	const AActor* Owner = GetOwningActor();
	const FBFBossLookAtChoice Choice = Mesh && Owner ? ChooseLookAt(ResolveLookAtTarget()) : FBFBossLookAtChoice();
	float Weight = 0.f;
	switch (Choice.Source)
	{
	case EBFBossLookAtSource::Forced:
		ShownSettings = LookAtSettings;
		Weight = 1.f;
		break;
	case EBFBossLookAtSource::Window:
		ShownSettings = WindowSettings;
		Weight = WindowAlpha;
		break;
	case EBFBossLookAtSource::Watch:
		ShownSettings = WatchSettings;
		Weight = WatchSettings->Weight;
		break;
	default:
		break;
	}
	if (!ShownSettings || !Mesh || !Owner)
	{
		return;
	}
	const UBFBossLookAtSettings& Settings = *ShownSettings;

	const FTransform ActorTransform = Owner->GetActorTransform();
	// The mesh shows the last frame's flinch. The head aims from where the animation has it, or the gaze would chase the flinch.
	const FVector PivotWorld = Mesh->GetBoneIndex(Settings.PivotBone) != INDEX_NONE
		? GetFlinchRemoval(Settings.PivotBone).TransformPosition(Mesh->GetBoneLocation(Settings.PivotBone)) : ActorTransform.GetLocation();

	const UBFBossWatchSettings* Watch = Cast<UBFBossWatchSettings>(&Settings);
	FBFBossLookAtGoal Goal;
	Goal.Weight = Weight;
	Goal.Neck = Watch ? BFBossLookAtRules::WatchNeck(Watch->ChainShares, Watch->NeckLiftDegrees, Watch->Weight)
		: FBFBossLookAtNeck{ Settings.ChainShares, 0.f, Settings.NeckLiftDegrees };
	Goal.FollowDegreesPerSecond = Settings.FollowSpeedDegreesPerSecond;
	Goal.FollowEaseSeconds = Settings.FollowEaseSeconds;
	Goal.BlendSeconds = BFBossLookAtRules::BlendSeconds(LookAtMotion.Weight, Weight, Settings.AlphaBlendSeconds, Settings.AlphaBlendOutSeconds);
	Goal.MaxTurnDegreesPerSecond = Watch ? Watch->MaxTurnDegreesPerSecond : 0.f;
	// While the look-at keeps its angles or lets go, the head keeps its last aim. Letting go moves only the weight, so the head
	// eases back to the clip instead of swinging to straight ahead.
	if (Choice.Point.IsSet())
	{
		Goal.Angles = FindDesiredLookAt(Settings, Choice.Point.GetValue(), ActorTransform, PivotWorld);
		if (Choice.Pitch.IsSet())
		{
			// The way up to the last window's aim does not run on into this one.
			Goal.Angles.Pitch = LookAtMotion.Angles.Pitch = Choice.Pitch.GetValue();
			LookAtMotion.Speed.Pitch = 0.f;
		}
	}
	else if (Choice.Source != EBFBossLookAtSource::None || LookAtMotion.Weight > 0.f)
	{
		Goal.Angles = LookAtMotion.Angles;
	}
	LookAtMotion = BFBossLookAtRules::Advance(LookAtMotion, Goal, DeltaSeconds);
	LookAtYaw = LookAtMotion.Angles.Yaw;
	LookAtPitch = LookAtMotion.Angles.Pitch;
	LookAtAlpha = LookAtMotion.Weight;

	const FVector AimLocal = BFBossLookAtRules::AimPoint(ActorTransform.InverseTransformPosition(PivotWorld), LookAtMotion.Angles, Settings.AimDistance);
	LookAtTarget = Mesh->GetComponentTransform().InverseTransformPosition(ActorTransform.TransformPosition(AimLocal));

	const auto Fill = [](TConstArrayView<float> Values, TConstArrayView<float*> Slots)
	{
		for (int32 Index = 0; Index < Slots.Num(); ++Index)
		{
			*Slots[Index] = Values.IsValidIndex(Index) ? Values[Index] : 0.f;
		}
	};
	Fill(BFBossLookAtRules::AimWeights(LookAtMotion.Neck), { &LookAtChainWeight0, &LookAtChainWeight1, &LookAtChainWeight2, &LookAtChainWeight3 });
	Fill(BFBossLookAtRules::SidewaysTurns(LookAtMotion.Neck), { &LookAtSidewaysTurn0, &LookAtSidewaysTurn1, &LookAtSidewaysTurn2 });
	LookAtNeckLift = LookAtMotion.Neck.LiftDegrees;
}
