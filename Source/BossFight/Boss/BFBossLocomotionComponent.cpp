#include "Boss/BFBossLocomotionComponent.h"

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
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

EBFBossMoveResult UBFBossLocomotionComponent::MoveToward(const AActor* Target, float StopDistance)
{
	if (!Settings || !Target || IsOwnerDead() || IsOtherMontageActive())
	{
		return EBFBossMoveResult::Busy;
	}
	if (IsTurning())
	{
		return EBFBossMoveResult::Turning;
	}
	const float SignedYaw = GetSignedYawTo(Target);
	const float Distance = GetDistanceTo(Target);
	return Apply(BFBossLocomotionRules::ChooseMove(SignedYaw, Distance, StopDistance, Settings->TurnStartAngle, bFacingLocked), Target, SignedYaw, Distance);
}

EBFBossMoveResult UBFBossLocomotionComponent::TurnToward(const AActor* Target)
{
	if (!Settings || !Target || IsOwnerDead() || IsOtherMontageActive())
	{
		return EBFBossMoveResult::Busy;
	}
	if (IsTurning())
	{
		return EBFBossMoveResult::Turning;
	}
	const float SignedYaw = GetSignedYawTo(Target);
	const float Distance = GetDistanceTo(Target);
	return Apply(BFBossLocomotionRules::ChooseMove(SignedYaw, 0.f, TNumericLimits<float>::Max(), Settings->TurnStartAngle, bFacingLocked), Target, SignedYaw, Distance);
}

EBFBossMoveResult UBFBossLocomotionComponent::Apply(EBFBossMove Move, const AActor* Target, float SignedYaw, float Distance)
{
	LogMove(Move, SignedYaw, Distance);
	switch (Move)
	{
	case EBFBossMove::Walk:
		if (!IsPlaying(Settings->WalkMontage))
		{
			StartWalk();
		}
		SetFocus(Target);
		SetRotationRate(Settings->WalkSteeringRate);
		return EBFBossMoveResult::Moving;
	case EBFBossMove::TurnLeft:
	case EBFBossMove::TurnRight:
		StopWalk();
		StartTurn(Move, Target);
		return EBFBossMoveResult::Turning;
	default:
		StopWalk();
		SetRotationRate(0.f);
		return EBFBossMoveResult::Arrived;
	}
}

void UBFBossLocomotionComponent::StopMoving()
{
	StopWalk();
	SetRotationRate(0.f);
	LastLoggedMove.Reset();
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
		const UAnimInstance* AnimInstance = GetAnimInstance();
		if (AnimInstance && AnimInstance->Montage_IsPlaying(LockMontage.Get())
			&& BFBossLocomotionRules::ShouldLockFacing(AnimInstance->Montage_GetPosition(LockMontage.Get()), LockPosition))
		{
			LockFacing();
		}
	}
	if (TrackedTarget.IsValid() && (!bFacingLocked || HitTrackingRate > 0.f))
	{
		SetAimedFocus(TrackedTarget.Get(), TrackedAimYaw);
	}
	UpdateTurnWarp();
}

void UBFBossLocomotionComponent::SetFacingLockPosition(const UAnimMontage* Montage, float InLockPosition)
{
	LockMontage = Montage;
	LockPosition = InLockPosition;
}

void UBFBossLocomotionComponent::BeginAttackTracking(const AActor* Target, float AimYawDegrees, float TrackingRate, float InHitTrackingRate)
{
	if (IsOwnerDead())
	{
		return;
	}
	StopWalk();
	bFacingLocked = false;
	LockMontage.Reset();
	LockPosition = -1.f;
	TrackedTarget = Target;
	TrackedAimYaw = AimYawDegrees;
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
	HitTrackingRate = 0.f;
	TrackedTarget.Reset();
	LockMontage.Reset();
	LockPosition = -1.f;
	SetRotationRate(0.f);
	LastLoggedMove.Reset();
	UE_LOG(LogBossFight, Log, TEXT("BFBossLoco tracking end yaw=%.2f frame=%llu"), GetOwner()->GetActorRotation().Yaw, GFrameCounter);
}

float UBFBossLocomotionComponent::GetSignedYawTo(const AActor* Target) const
{
	const AActor* Owner = GetOwner();
	return Owner && Target ? BFBossLocomotionRules::SignedYawToTarget(Owner->GetActorLocation(), Owner->GetActorRotation().Yaw, Target->GetActorLocation()) : 0.f;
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

UAnimInstance* UBFBossLocomotionComponent::GetAnimInstance() const
{
	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	return Character && Character->GetMesh() ? Character->GetMesh()->GetAnimInstance() : nullptr;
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
	return Active && Active != Settings->WalkMontage && !IsTurnMontage(Active);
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
}

void UBFBossLocomotionComponent::StopWalk()
{
	UAnimInstance* AnimInstance = GetAnimInstance();
	if (AnimInstance && IsPlaying(Settings ? Settings->WalkMontage.Get() : nullptr))
	{
		AnimInstance->Montage_Stop(Settings->WalkBlendOut, Settings->WalkMontage);
	}
}

void UBFBossLocomotionComponent::StartTurn(EBFBossMove Move, const AActor* Target)
{
	UAnimInstance* AnimInstance = GetAnimInstance();
	const bool bLeft = Move == EBFBossMove::TurnLeft;
	UAnimMontage* Small = bLeft ? Settings->TurnSmallLeftMontage.Get() : Settings->TurnSmallRightMontage.Get();
	const float SignedYaw = GetSignedYawTo(Target);
	UAnimMontage* Turn = BFBossLocomotionRules::UseSmallTurn(SignedYaw, Settings->TurnSmallMaxAngle, Small != nullptr) ? Small
		: (bLeft ? Settings->TurnLeftMontage.Get() : Settings->TurnRightMontage.Get());
	SetRotationRate(0.f);
	if (!AnimInstance || !Turn || AnimInstance->Montage_Play(Turn) <= 0.f)
	{
		return;
	}
	TurnTarget = Target;
	TurnMontage = Turn;
	TurnStartYaw = GetOwner()->GetActorRotation().Yaw;
	TurnWarpYaw = BFBossLocomotionRules::TurnWarpYaw(TurnStartYaw, SignedYaw, Settings->TurnWarpMaxAngle);
	UpdateTurnWarp();
	UE_LOG(LogBossFight, Log, TEXT("BFBossLoco turn warp begin montage=%s yaw=%.2f yaw_to=%.2f warp_yaw=%.2f max=%.1f frame=%llu time=%.4f"), *GetNameSafe(Turn), TurnStartYaw, SignedYaw,
		TurnWarpYaw, Settings->TurnWarpMaxAngle, GFrameCounter, GetWorld()->GetTimeSeconds());
}

void UBFBossLocomotionComponent::UpdateTurnWarp()
{
	UMotionWarpingComponent* MotionWarping = GetMotionWarping();
	const AActor* Target = TurnTarget.Get();
	if (!MotionWarping || !Settings || !TurnMontage.IsValid())
	{
		return;
	}
	if (!Target || !IsPlaying(TurnMontage.Get()))
	{
		MotionWarping->RemoveWarpTarget(Settings->TurnWarpTargetName);
		TurnTarget.Reset();
		TurnMontage.Reset();
		return;
	}
	// The facing was fixed when the turn started (TurnWarpYaw). Only the location follows the boss.
	MotionWarping->AddOrUpdateWarpTargetFromLocationAndRotation(Settings->TurnWarpTargetName, GetOwner()->GetActorLocation(), FRotator(0.f, TurnWarpYaw, 0.f));
}

void UBFBossLocomotionComponent::LogMove(EBFBossMove Move, float SignedYaw, float Distance)
{
	if (LastLoggedMove == Move)
	{
		return;
	}
	LastLoggedMove = Move;
	UE_LOG(LogBossFight, Log, TEXT("BFBossLoco move=%s yaw_to=%.2f distance=%.1f yaw=%.2f locked=%d frame=%llu time=%.4f"), *UEnum::GetValueAsString(Move), SignedYaw, Distance,
		GetOwner()->GetActorRotation().Yaw, bFacingLocked ? 1 : 0, GFrameCounter, GetWorld()->GetTimeSeconds());
}
