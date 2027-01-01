#include "Boss/BFBossLocomotionComponent.h"

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFAnimNotify_GameplayCue.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Arena/BFArenaBoundary.h"
#include "Boss/BFBossAimRules.h"
#include "Boss/BFBossDiveRules.h"
#include "Boss/BFBossLocomotionRules.h"
#include "Boss/BFBossLocomotionSettings.h"
#include "BossFight.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MotionWarpingComponent.h"

UBFBossLocomotionComponent::UBFBossLocomotionComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UBFBossLocomotionComponent::BeginPlay()
{
	Super::BeginPlay();

	if (ACharacter* Character = Cast<ACharacter>(GetOwner()))
	{
		Character->bUseControllerRotationYaw = false;
	}
	if (UCharacterMovementComponent* Movement = GetMovement())
	{
		Movement->bOrientRotationToMovement = false;
		Movement->bUseControllerDesiredRotation = true;
		Movement->bAllowPhysicsRotationDuringAnimRootMotion = true;
	}
	SetRotationRate(0.f);
}

bool UBFBossLocomotionComponent::CanMove() const
{
	return Settings && !bFacingLocked && !IsOwnerDead() && !IsOtherMontageActive();
}

EBFBossMoveResult UBFBossLocomotionComponent::MoveToward(const AActor* Target, float StopDistance)
{
	const EBFBossMoveResult Result = Target ? Walk(GetDistanceTo(Target) - StopDistance) : EBFBossMoveResult::Busy;
	if (Result == EBFBossMoveResult::Moving)
	{
		SetFocus(Target);
	}
	return Result;
}

EBFBossMoveResult UBFBossLocomotionComponent::MoveTowardPlace(const FVector& Place)
{
	const AActor* Owner = GetOwner();
	const EBFBossMoveResult Result = Walk(BFBossLocomotionRules::DistanceAhead(Owner->GetActorLocation(), Owner->GetActorRotation().Yaw, Place));
	AAIController* Controller = GetAIController();
	if (Result == EBFBossMoveResult::Moving && Controller)
	{
		Controller->SetFocalPoint(Place);
	}
	return Result;
}

EBFBossMoveResult UBFBossLocomotionComponent::Walk(float DistanceLeft)
{
	if (!CanMove())
	{
		return EBFBossMoveResult::Busy;
	}
	if (IsTurning())
	{
		return EBFBossMoveResult::Turning;
	}
	if (DistanceLeft <= Settings->WalkStopTravel)
	{
		StopMoving();
		return EBFBossMoveResult::Arrived;
	}
	if (!IsPlaying(Settings->WalkMontage))
	{
		StartWalk();
	}
	SetRotationRate(Settings->WalkSteeringRate);
	return EBFBossMoveResult::Moving;
}

EBFBossMoveResult UBFBossLocomotionComponent::TurnToward(const AActor* Target)
{
	return Target ? Turn(GetSignedYawTo(Target)) : EBFBossMoveResult::Busy;
}

EBFBossMoveResult UBFBossLocomotionComponent::TurnTowardPlace(const FVector& Place)
{
	return Turn(GetSignedYawToPlace(Place));
}

EBFBossMoveResult UBFBossLocomotionComponent::Turn(float SignedYaw)
{
	if (!CanMove())
	{
		return EBFBossMoveResult::Busy;
	}
	if (IsTurning())
	{
		return EBFBossMoveResult::Turning;
	}
	StopMoving();
	return StartTurn(SignedYaw) ? EBFBossMoveResult::Turning : EBFBossMoveResult::Busy;
}

void UBFBossLocomotionComponent::StopMoving()
{
	StopWalk();
	SetRotationRate(0.f);
}

void UBFBossLocomotionComponent::ResetForRetry()
{
	StopWalk();
	EndPawWatch();
	bFacingLocked = false;
	TrackingRate = 0.f;
	HitTrackingRate = 0.f;
	TrackedTarget.Reset();
	TrackedAimYaw = 0.f;
	LockMontage.Reset();
	LockPosition = -1.f;
	TrackingStart = 0.f;
	ResetTurnTiming();
	EndDive();
	EndAims();
	UMotionWarpingComponent* MotionWarping = GetMotionWarping();
	if (MotionWarping && Settings)
	{
		MotionWarping->RemoveWarpTarget(Settings->TurnWarpTargetName);
	}
	TurnMontage.Reset();
	TurnStartYaw = 0.f;
	TurnWarpYaw = 0.f;
	SetRotationRate(0.f);
	if (AAIController* Controller = GetAIController())
	{
		for (EAIFocusPriority::Type Priority = 0; Priority <= EAIFocusPriority::LastFocusPriority; ++Priority)
		{
			Controller->ClearFocus(Priority);
		}
	}
}

namespace
{
	constexpr float FocusPointDistance = 1000.f;
}

void UBFBossLocomotionComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (TrackedTarget.IsValid() && !bFacingLocked && LockMontage.IsValid())
	{
		if (IsPlaying(LockMontage.Get()))
		{
			const float Position = GetAnimInstance()->Montage_GetPosition(LockMontage.Get());
			if (BFBossLocomotionRules::ShouldTrack(Position, TrackingStart))
			{
				SetRotationRate(GetTrackingRate(Position, DeltaTime));
			}
			// Before the lock: the windows that follow it must find their targets, or the engine turns them off for good.
			UpdateDiveWarp();
			if (BFBossLocomotionRules::ShouldLockFacing(Position, LockPosition))
			{
				LockFacing();
			}
		}
	}
	if (TrackedTarget.IsValid() && IsPlaying(LockMontage.Get()))
	{
		const float Position = GetAnimInstance()->Montage_GetPosition(LockMontage.Get());
		if (bFacingLocked)
		{
			SetRotationRate(BFBossLocomotionRules::HitTurnRate(HitTrackingRate, Position, HitSlowdownStart, HitTrackingEnd));
		}
		UpdateAimWarps(Position);
	}
	if (TrackedTarget.IsValid() && (!bFacingLocked || HitTrackingRate > 0.f))
	{
		SetAimedFocus(TrackedTarget.Get(), TrackedAimYaw);
	}
	UpdateTurnWarp();
}

void UBFBossLocomotionComponent::SetFacingLockPosition(const UAnimMontage* Montage, float InLockPosition, float InTrackingStart)
{
	LockMontage = Montage;
	LockPosition = InLockPosition;
	TrackingStart = InTrackingStart;
	if (!BFBossLocomotionRules::ShouldTrack(0.f, TrackingStart))
	{
		SetRotationRate(0.f);
	}
}

void UBFBossLocomotionComponent::SetTurnCurve(const FBFBossTurnCurve& InTurnCurve, float InTurnEaseSeconds)
{
	TurnCurve = InTurnCurve;
	TurnEaseSeconds = InTurnEaseSeconds;
	if (TurnCurve.IsSet())
	{
		SetRotationRate(0.f);
	}
}

void UBFBossLocomotionComponent::SetHitTrackingEnd(float InHitSlowdownStart, float InHitTrackingEnd)
{
	HitSlowdownStart = InHitSlowdownStart;
	HitTrackingEnd = InHitTrackingEnd;
}

void UBFBossLocomotionComponent::ResetTurnTiming()
{
	TurnCurve = FBFBossTurnCurve();
	TurnEaseSeconds = 0.f;
	HitSlowdownStart = 0.f;
	HitTrackingEnd = 0.f;
}

float UBFBossLocomotionComponent::GetTrackingRate(float Position, float DeltaTime) const
{
	if (!TurnCurve.IsSet())
	{
		return TrackingRate;
	}
	const AActor* Owner = GetOwner();
	const float Step = DeltaTime * GetAnimInstance()->Montage_GetEffectivePlayRate(LockMontage.Get());
	const float AimYaw = BFBossLocomotionRules::AimedFacingYaw(Owner->GetActorLocation(), TrackedTarget->GetActorLocation(), TrackedAimYaw);
	return BFBossLocomotionRules::SlowTowardAim(TrackingRate * TurnCurve.GetScale(Position, Step), FRotator::NormalizeAxis(AimYaw - Owner->GetActorRotation().Yaw), TurnEaseSeconds);
}

void UBFBossLocomotionComponent::BeginDive(const FBFBossDive& InDive)
{
	Dive = InDive;
}

void UBFBossLocomotionComponent::BeginAims(TConstArrayView<FBFBossAim> InAims)
{
	Aims = InAims;
	AimClipEnds.Init(FTransform::Identity, Aims.Num());
}

void UBFBossLocomotionComponent::BeginAttackTracking(const AActor* Target, float AimYawDegrees, float InTrackingRate, float InHitTrackingRate)
{
	if (IsOwnerDead())
	{
		return;
	}
	StopWalk();
	bFacingLocked = false;
	LockMontage.Reset();
	LockPosition = -1.f;
	TrackingStart = 0.f;
	ResetTurnTiming();
	EndDive();
	EndAims();
	TrackedTarget = Target;
	TrackedAimYaw = AimYawDegrees;
	TrackingRate = InTrackingRate;
	HitTrackingRate = InHitTrackingRate;
	SetAimedFocus(Target, AimYawDegrees);
	SetRotationRate(TrackingRate);
	UE_LOG(LogBossFight, Log, TEXT("BFBossLoco tracking begin target=%s rate=%.1f hit_rate=%.1f aim=%.1f yaw_to=%.2f frame=%llu"), *GetNameSafe(Target), TrackingRate, HitTrackingRate, AimYawDegrees,
		GetSignedYawTo(Target), GFrameCounter);
}

void UBFBossLocomotionComponent::LockFacing()
{
	bFacingLocked = true;
	SetRotationRate(HitTrackingRate);
	const UAnimInstance* AnimInstance = GetAnimInstance();
	const float MontagePosition = AnimInstance && LockMontage.IsValid() ? AnimInstance->Montage_GetPosition(LockMontage.Get()) : -1.f;
	UE_LOG(LogBossFight, Log, TEXT("BFBossLoco facing locked yaw=%.2f hit_rate=%.1f montage_position=%.4f lock_at=%.4f frame=%llu time=%.4f"), GetOwner()->GetActorRotation().Yaw, HitTrackingRate,
		MontagePosition, LockPosition, GFrameCounter, GetWorld()->GetTimeSeconds());
}

void UBFBossLocomotionComponent::EndAttackTracking()
{
	bFacingLocked = false;
	TrackingRate = 0.f;
	HitTrackingRate = 0.f;
	TrackedTarget.Reset();
	LockMontage.Reset();
	LockPosition = -1.f;
	TrackingStart = 0.f;
	ResetTurnTiming();
	EndDive();
	EndAims();
	SetRotationRate(0.f);
	UE_LOG(LogBossFight, Log, TEXT("BFBossLoco tracking end yaw=%.2f frame=%llu"), GetOwner()->GetActorRotation().Yaw, GFrameCounter);
}

float UBFBossLocomotionComponent::GetSignedYawTo(const AActor* Target) const
{
	return GetOwner() && Target ? GetSignedYawToPlace(Target->GetActorLocation()) : 0.f;
}

float UBFBossLocomotionComponent::GetSignedYawToPlace(const FVector& Place) const
{
	const AActor* Owner = GetOwner();
	return BFBossLocomotionRules::SignedYawToTarget(Owner->GetActorLocation(), Owner->GetActorRotation().Yaw, Place);
}

float UBFBossLocomotionComponent::GetDistanceTo(const AActor* Target) const
{
	const AActor* Owner = GetOwner();
	return Owner && Target ? static_cast<float>(FVector::Dist2D(Owner->GetActorLocation(), Target->GetActorLocation())) : 0.f;
}

UMotionWarpingComponent* UBFBossLocomotionComponent::GetMotionWarping() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UMotionWarpingComponent>() : nullptr;
}

USkeletalMeshComponent* UBFBossLocomotionComponent::GetMesh() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	return Character ? Character->GetMesh() : nullptr;
}

UAnimInstance* UBFBossLocomotionComponent::GetAnimInstance() const
{
	const USkeletalMeshComponent* Mesh = GetMesh();
	return Mesh ? Mesh->GetAnimInstance() : nullptr;
}

UCharacterMovementComponent* UBFBossLocomotionComponent::GetMovement() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	return Character ? Character->GetCharacterMovement() : nullptr;
}

AAIController* UBFBossLocomotionComponent::GetAIController() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn ? Cast<AAIController>(Pawn->GetController()) : nullptr;
}

void UBFBossLocomotionComponent::SetRotationRate(float DegreesPerSecond) const
{
	if (UCharacterMovementComponent* Movement = GetMovement())
	{
		Movement->RotationRate = FRotator(0.f, DegreesPerSecond, 0.f);
	}
}

void UBFBossLocomotionComponent::SetFocus(const AActor* Target) const
{
	if (AAIController* Controller = GetAIController())
	{
		Controller->SetFocus(const_cast<AActor*>(Target));
	}
}

void UBFBossLocomotionComponent::SetAimedFocus(const AActor* Target, float AimYawDegrees) const
{
	AAIController* Controller = GetAIController();
	if (!Controller || !Target)
	{
		return;
	}
	const FVector Location = GetOwner()->GetActorLocation();
	const float Yaw = BFBossLocomotionRules::AimedFacingYaw(Location, Target->GetActorLocation(), AimYawDegrees);
	Controller->SetFocalPoint(Location + FRotator(0.f, Yaw, 0.f).Vector() * FocusPointDistance);
}

bool UBFBossLocomotionComponent::IsPlaying(const UAnimMontage* Montage) const
{
	const UAnimInstance* AnimInstance = GetAnimInstance();
	return Montage && AnimInstance && AnimInstance->Montage_IsPlaying(Montage);
}

bool UBFBossLocomotionComponent::IsTurning() const
{
	const UAnimInstance* AnimInstance = GetAnimInstance();
	if (!Settings)
	{
		return false;
	}
	for (const UAnimMontage* Turn : { Settings->TurnLeftMontage.Get(), Settings->TurnRightMontage.Get(), Settings->TurnSmallLeftMontage.Get(), Settings->TurnSmallRightMontage.Get() })
	{
		if (Turn && AnimInstance && AnimInstance->Montage_IsPlaying(Turn)
			&& !BFBossLocomotionRules::CanLeaveTurn(AnimInstance->Montage_GetPosition(Turn), Turn->GetPlayLength(), Settings->TurnInterruptibleBeforeEnd))
		{
			return true;
		}
	}
	return false;
}

bool UBFBossLocomotionComponent::IsOwnerDead() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	return ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead);
}

bool UBFBossLocomotionComponent::IsOtherMontageActive() const
{
	const UAnimInstance* AnimInstance = GetAnimInstance();
	const FAnimMontageInstance* Instance = AnimInstance ? AnimInstance->GetActiveMontageInstance() : nullptr;
	const UAnimMontage* Active = Instance && Instance->IsPlaying() ? Instance->Montage.Get() : nullptr;
	return Active && (!Settings || (Active != Settings->WalkMontage && !IsTurnMontage(Active)));
}

bool UBFBossLocomotionComponent::IsTurnMontage(const UAnimMontage* Montage) const
{
	return Montage && (Montage == Settings->TurnLeftMontage || Montage == Settings->TurnRightMontage || Montage == Settings->TurnSmallLeftMontage
		|| Montage == Settings->TurnSmallRightMontage);
}

void UBFBossLocomotionComponent::StartWalk()
{
	UAnimInstance* AnimInstance = GetAnimInstance();
	UAnimMontage* Walk = Settings->WalkMontage;
	if (!AnimInstance || !Walk || AnimInstance->Montage_Play(Walk) <= 0.f)
	{
		return;
	}
	const FName Section = Walk->GetSectionName(0);
	AnimInstance->Montage_SetNextSection(Section, Section, Walk);
	UE_LOG(LogBossFight, Log, TEXT("BFBossLoco walk begin yaw=%.2f frame=%llu time=%.4f"), GetOwner()->GetActorRotation().Yaw, GFrameCounter, GetWorld()->GetTimeSeconds());
}

void UBFBossLocomotionComponent::StopWalk()
{
	UAnimInstance* AnimInstance = GetAnimInstance();
	if (AnimInstance && IsPlaying(Settings ? Settings->WalkMontage.Get() : nullptr))
	{
		BeginPawWatch();
		AnimInstance->Montage_Stop(Settings->WalkBlendOut, Settings->WalkMontage);
		UE_LOG(LogBossFight, Log, TEXT("BFBossLoco walk end yaw=%.2f frame=%llu time=%.4f"), GetOwner()->GetActorRotation().Yaw, GFrameCounter, GetWorld()->GetTimeSeconds());
	}
}

void UBFBossLocomotionComponent::BeginPawWatch()
{
	EndPawWatch();
	const UAnimMontage* Walk = Settings->WalkMontage;
	const float Position = GetAnimInstance()->Montage_GetPosition(Walk);
	for (const FBFBossPaw& Paw : Settings->Paws)
	{
		const bool bStepDue = Walk->Notifies.ContainsByPredicate([this, &Paw, Walk, Position](const FAnimNotifyEvent& Event)
		{
			const UBFAnimNotify_GameplayCue* Step = Cast<UBFAnimNotify_GameplayCue>(Event.Notify);
			return Step && Step->FloorBone == Paw.FloorBone && BFBossLocomotionRules::IsStepDue(Position, Event.GetTriggerTime(), Walk->GetPlayLength(), Settings->PawStepLead);
		});
		WatchedPaws.Add({ Paw, bStepDue || GetPawRise(Paw) >= Settings->PawStepRise });
	}
	PoseFinalizedHandle = GetMesh()->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateUObject(this, &ThisClass::UpdatePawWatch));
}

void UBFBossLocomotionComponent::EndPawWatch()
{
	WatchedPaws.Reset();
	if (PoseFinalizedHandle.IsValid())
	{
		GetMesh()->UnregisterOnBoneTransformsFinalizedDelegate(PoseFinalizedHandle);
		PoseFinalizedHandle.Reset();
	}
}

void UBFBossLocomotionComponent::UpdatePawWatch()
{
	const UAnimInstance* AnimInstance = GetAnimInstance();
	// The next move has steps of its own.
	if (!AnimInstance || IsOwnerDead() || AnimInstance->GetActiveMontageInstance())
	{
		EndPawWatch();
		return;
	}
	for (int32 Index = WatchedPaws.Num() - 1; Index >= 0; --Index)
	{
		FWatchedPaw& Watched = WatchedPaws[Index];
		if (BFBossLocomotionRules::LandsPaw(Watched.bInTheAir, GetPawRise(Watched.Paw), Settings->PawStepRise, Settings->PawContactGap))
		{
			UBFAnimNotify_GameplayCue::Execute(*GetMesh(), BFGameplayTags::GameplayCue_Dragon_Footfall_Light, Watched.Paw.FloorBone, Settings->WalkMontage);
			WatchedPaws.RemoveAt(Index);
		}
	}
	if (WatchedPaws.IsEmpty() || !AnimInstance->GetInstanceForMontage(Settings->WalkMontage))
	{
		EndPawWatch();
	}
}

float UBFBossLocomotionComponent::GetPawRise(const FBFBossPaw& Paw) const
{
	// The mesh's origin is on the floor.
	const USkeletalMeshComponent* Mesh = GetMesh();
	double Lowest = UE_BIG_NUMBER;
	for (const FName Toe : Paw.ToeBones)
	{
		Lowest = FMath::Min(Lowest, Mesh->GetSocketLocation(Toe).Z - Mesh->GetComponentLocation().Z);
	}
	return static_cast<float>(Lowest) - Paw.StandingHeight;
}

bool UBFBossLocomotionComponent::StartTurn(float SignedYaw)
{
	UAnimInstance* AnimInstance = GetAnimInstance();
	const bool bLeft = SignedYaw < 0.f;
	UAnimMontage* Small = bLeft ? Settings->TurnSmallLeftMontage.Get() : Settings->TurnSmallRightMontage.Get();
	UAnimMontage* Turn = BFBossLocomotionRules::UseSmallTurn(SignedYaw, Settings->TurnSmallMaxAngle, Small != nullptr) ? Small
		: (bLeft ? Settings->TurnLeftMontage.Get() : Settings->TurnRightMontage.Get());
	if (!AnimInstance || !Turn || AnimInstance->Montage_Play(Turn) <= 0.f)
	{
		return false;
	}
	TurnMontage = Turn;
	TurnStartYaw = GetOwner()->GetActorRotation().Yaw;
	TurnWarpYaw = BFBossLocomotionRules::TurnWarpYaw(TurnStartYaw, SignedYaw, Settings->TurnWarpMaxAngle);
	UpdateTurnWarp();
	UE_LOG(LogBossFight, Log, TEXT("BFBossLoco turn warp begin montage=%s yaw=%.2f yaw_to=%.2f warp_yaw=%.2f max=%.1f frame=%llu time=%.4f"), *GetNameSafe(Turn), TurnStartYaw, SignedYaw,
		TurnWarpYaw, Settings->TurnWarpMaxAngle, GFrameCounter, GetWorld()->GetTimeSeconds());
	return true;
}

void UBFBossLocomotionComponent::UpdateTurnWarp()
{
	UMotionWarpingComponent* MotionWarping = GetMotionWarping();
	if (!MotionWarping || !Settings || !TurnMontage.IsValid())
	{
		return;
	}
	if (!IsPlaying(TurnMontage.Get()))
	{
		MotionWarping->RemoveWarpTarget(Settings->TurnWarpTargetName);
		TurnMontage.Reset();
		return;
	}
	// The facing was fixed when the turn started (TurnWarpYaw). Only the location follows the boss.
	MotionWarping->AddOrUpdateWarpTargetFromLocationAndRotation(Settings->TurnWarpTargetName, GetOwner()->GetActorLocation(), FRotator(0.f, TurnWarpYaw, 0.f));
}

void UBFBossLocomotionComponent::UpdateDiveWarp()
{
	const ACharacter* Boss = Cast<ACharacter>(GetOwner());
	UMotionWarpingComponent* MotionWarping = GetMotionWarping();
	const AActor* Target = TrackedTarget.Get();
	const UAnimMontage* Montage = LockMontage.Get();
	if (!Dive.IsSet() || !Boss || !MotionWarping || !Target || !Montage)
	{
		return;
	}
	const float Position = GetAnimInstance()->Montage_GetPosition(Montage);
	const auto TravelToEndOf = [Boss, Montage, Position](FName WarpTarget)
	{
		TArray<FMotionWarpingWindowData> Windows;
		UMotionWarpingUtilities::GetMotionWarpingWindowsForWarpTargetFromAnimation(Montage, WarpTarget, Windows);
		if (Windows.IsEmpty())
		{
			return 0.f;
		}
		const FVector Travel = UMotionWarpingUtilities::ExtractRootMotionFromAnimation(Montage, Position, Windows[0].EndTime).GetTranslation();
		return static_cast<float>(Boss->GetBaseRotationOffset().RotateVector(Travel).X);
	};
	const FBFBossDiveTravel Travel{ TravelToEndOf(Dive.GlideTarget), TravelToEndOf(Dive.ImpactTarget), TravelToEndOf(Dive.StopTarget) };
	const FVector Root = Boss->GetActorLocation();
	const FBFBossDivePath Path = BFBossDiveRules::PlanPath(Dive, Travel, Root, Boss->GetActorForwardVector(), Target->GetActorLocation(),
		[this](const FVector& Start, const FVector& Direction) { return ABFArenaBoundary::GetBossRoom(GetWorld(), Start, Direction, Dive.ArenaMargin); });
	MotionWarping->AddOrUpdateWarpTargetFromLocation(Dive.GlideTarget, Path.Glide);
	MotionWarping->AddOrUpdateWarpTargetFromLocation(Dive.ImpactTarget, Path.Impact);
	MotionWarping->AddOrUpdateWarpTargetFromLocation(Dive.StopTarget, Path.Stop);
	UE_CLOG(BFBossLocomotionRules::ShouldLockFacing(Position, LockPosition), LogBossFight, Log,
		TEXT("BFBossLoco dive locked target=%s at=%s root=%s distance=%.1f glide=%s impact=%s stop=%s slide=%.1f frame=%llu time=%.4f"), *GetNameSafe(Target),
		*Target->GetActorLocation().ToCompactString(), *Root.ToCompactString(), FVector::Dist2D(Root, Target->GetActorLocation()), *Path.Glide.ToCompactString(), *Path.Impact.ToCompactString(),
		*Path.Stop.ToCompactString(), FVector::Dist2D(Path.Impact, Path.Stop), GFrameCounter, GetWorld()->GetTimeSeconds());
}

void UBFBossLocomotionComponent::EndDive()
{
	UMotionWarpingComponent* MotionWarping = GetMotionWarping();
	if (MotionWarping && Dive.IsSet())
	{
		MotionWarping->RemoveWarpTargets({ Dive.GlideTarget, Dive.ImpactTarget, Dive.StopTarget });
	}
	Dive = FBFBossDive();
}

void UBFBossLocomotionComponent::UpdateAimWarps(float Position)
{
	const ACharacter* Boss = Cast<ACharacter>(GetOwner());
	UMotionWarpingComponent* MotionWarping = GetMotionWarping();
	if (!Boss || !MotionWarping)
	{
		return;
	}
	const FVector Place = TrackedTarget->GetActorLocation();
	for (; Aims.IsValidIndex(NextAim) && Position >= Aims[NextAim].LockPosition; ++NextAim)
	{
		const FMotionWarpingTarget* End = MotionWarping->FindWarpTarget(Aims[NextAim].WarpTarget);
		UE_LOG(LogBossFight, Log, TEXT("BFBossLoco aim locked aim=%s target=%s at=%s end=%s end_yaw=%.2f clip_end=%s clip_yaw=%.2f montage_position=%.4f lock_at=%.4f frame=%llu time=%.4f"),
			*Aims[NextAim].WarpTarget.ToString(), *GetNameSafe(TrackedTarget.Get()), *Place.ToCompactString(), End ? *End->Location.ToCompactString() : TEXT("none"),
			End ? End->Rotation.Yaw : 0.0, *AimClipEnds[NextAim].GetLocation().ToCompactString(), AimClipEnds[NextAim].Rotator().Yaw, Position, Aims[NextAim].LockPosition, GFrameCounter,
			GetWorld()->GetTimeSeconds());
	}
	const FTransform MeshOffset(Boss->GetBaseRotationOffset());
	// Every aim has its target from the first tick on: a window that opens without one is turned off for good.
	for (int32 Index = NextAim; Index < Aims.Num(); ++Index)
	{
		const FBFBossAim& Aim = Aims[Index];
		TArray<FMotionWarpingWindowData> Windows;
		UMotionWarpingUtilities::GetMotionWarpingWindowsForWarpTargetFromAnimation(LockMontage.Get(), Aim.WarpTarget, Windows);
		if (Windows.IsEmpty())
		{
			continue;
		}
		if (Position <= Windows[0].StartTime)
		{
			const FTransform Travel = UMotionWarpingUtilities::ExtractRootMotionFromAnimation(LockMontage.Get(), Position, Windows[0].EndTime);
			AimClipEnds[Index] = MeshOffset.Inverse() * Travel * MeshOffset * Boss->GetActorTransform();
		}
		const FTransform End = BFBossAimRules::PlanEnd(Aim, AimClipEnds[Index], Place,
			[this, &Aim](const FVector& Start, const FVector& Direction) { return ABFArenaBoundary::GetBossRoom(GetWorld(), Start, Direction, Aim.ArenaMargin); });
		MotionWarping->AddOrUpdateWarpTargetFromTransform(Aim.WarpTarget, End);
	}
}

void UBFBossLocomotionComponent::EndAims()
{
	if (UMotionWarpingComponent* MotionWarping = GetMotionWarping())
	{
		for (const FBFBossAim& Aim : Aims)
		{
			MotionWarping->RemoveWarpTarget(Aim.WarpTarget);
		}
	}
	Aims.Reset();
	AimClipEnds.Reset();
	NextAim = 0;
}
