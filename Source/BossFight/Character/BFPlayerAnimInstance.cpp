#include "Character/BFPlayerAnimInstance.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFFlaskAbility.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AnimCharacterMovementLibrary.h"
#include "AnimDistanceMatchingLibrary.h"
#include "Animation/AnimNode_StateMachine.h"
#include "Animation/AnimSequence.h"
#include "BlendSpacePlayerLibrary.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFPlayerMovementRules.h"
#include "Character/BFPlayerMovementSettings.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "SequenceEvaluatorLibrary.h"

namespace
{
	const FName StopDistanceCurveName(TEXT("Distance"));
	const FName LocomotionStateMachineName(TEXT("Locomotion"));
	const FName StopStateName(TEXT("Stop"));
	const FName FlaskChainSlotName(TEXT("UpperBodyChain"));

	float PredictStopDistance(const UCharacterMovementComponent& Movement)
	{
		return UAnimCharacterMovementLibrary::PredictGroundMovementStopLocation(Movement.Velocity, Movement.bUseSeparateBrakingFriction,
			Movement.BrakingFriction, Movement.GroundFriction, Movement.BrakingFrictionFactor, Movement.BrakingDecelerationWalking).Size2D();
	}
}

UBFPlayerAnimInstance::UBFPlayerAnimInstance()
{
	RootMotionMode = ERootMotionMode::RootMotionFromMontagesOnly;
}

void UBFPlayerAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const APawn* Pawn = TryGetPawnOwner();
	if (!Pawn)
	{
		return;
	}

	const FVector Velocity = Pawn->GetVelocity();
	const FVector Forward = Pawn->GetActorForwardVector();
	const FVector Right = Pawn->GetActorRightVector();
	GroundSpeed = Velocity.Size2D();
	Direction = GroundSpeed > UE_KINDA_SMALL_NUMBER
		? FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Velocity, Right), FVector::DotProduct(Velocity, Forward)))
		: 0.f;

	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	bIsLockedOn = ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_LockOn);
	bIsSprinting = ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_Sprint);
	bIsDodging = ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_Dodge);
	bIsStrafing = bIsLockedOn && !bIsSprinting && !bIsDodging;
	bGuardRaised = ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_Guard);
	bGuardLowered = !bGuardRaised;

	UpdateFlaskMotion(ASC);
	UpdateLockOnStrafeClip(Pawn);
	UpdateLocomotionState(Pawn);
}

void UBFPlayerAnimInstance::UpdateFlaskMotion(const UAbilitySystemComponent* ASC)
{
	if (const UBFFlaskAbility* Flask = ASC ? UBFFlaskAbility::FindActive(*ASC) : nullptr)
	{
		bFlaskChaining = Flask->ShouldShowChainMotion();
		return;
	}
	// A cancelled drink blends out from the clip it showed.
	const bool bBlendingOut = MontageInstances.ContainsByPredicate([](const FAnimMontageInstance* Instance)
	{
		return Instance && Instance->Montage && Instance->Montage->IsValidSlot(FlaskChainSlotName);
	});
	bFlaskChaining = bFlaskChaining && bBlendingOut;
}

void UBFPlayerAnimInstance::UpdateLocomotionState(const APawn* Pawn)
{
	const ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(Pawn);
	const UBFPlayerMovementSettings* Settings = Player ? Player->MovementSettings.Get() : nullptr;
	const UCharacterMovementComponent* Movement = Player ? Player->GetCharacterMovement() : nullptr;
	if (!Settings || !Movement)
	{
		return;
	}

	const FAnimNode_StateMachine* Machine = GetStateMachineInstanceFromName(LocomotionStateMachineName);
	LocomotionStateName = Machine ? Machine->GetCurrentStateName() : NAME_None;
	if (LocomotionStateName != StopStateName)
	{
		bStopClipFinished = false;
	}
	bHasMoveIntent = !Movement->GetCurrentAcceleration().IsNearlyZero();
	StopDistanceRemaining = bHasMoveIntent ? 0.f : PredictStopDistance(*Movement);

	FBFLocomotionTransitionInput Input;
	Input.bHasMoveIntent = bHasMoveIntent;
	Input.GroundSpeed = GroundSpeed;
	Input.MoveSpeedThreshold = Settings->MoveSpeedThreshold;
	Input.StopSpeedThreshold = Settings->StopSpeedThreshold;
	Input.bCanStop = !bIsLockedOn && !bIsDodging;
	Input.bStopClipFinished = bStopClipFinished;
	const FBFLocomotionTransitions Transitions = BFPlayerMovementRules::SelectLocomotionTransitions(Input);
	bShouldEnterMove = Transitions.bShouldEnterMove;
	bShouldEnterStop = Transitions.bShouldEnterStop;
	bShouldEnterIdle = Transitions.bShouldEnterIdle;
	bShouldLeaveStop = Transitions.bShouldLeaveStop;

	MoveStartPosition = Settings->MoveStartPosition;
	StopToIdleBlendSeconds = Settings->StopToIdleBlendSeconds;
	StopClip = Settings->GetStopSettings(Player->GetLocomotionGait()).Clip;
}

void UBFPlayerAnimInstance::OnMoveBecomeRelevant(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	EAnimNodeReferenceConversionResult Result;
	const FBlendSpacePlayerReference Player = UBlendSpacePlayerLibrary::ConvertToBlendSpacePlayer(Node, Result);
	if (Result != EAnimNodeReferenceConversionResult::Succeeded)
	{
		return;
	}

	UBlendSpacePlayerLibrary::SetAccumulatedTime(Player, MoveStartPosition);
	AppliedMoveStartPosition = UBlendSpacePlayerLibrary::GetAccumulatedTime(Player);
	++MoveEntryCount;
}

void UBFPlayerAnimInstance::OnStopBecomeRelevant(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	EAnimNodeReferenceConversionResult Result;
	const FSequenceEvaluatorReference Evaluator = USequenceEvaluatorLibrary::ConvertToSequenceEvaluator(Node, Result);
	if (Result != EAnimNodeReferenceConversionResult::Succeeded)
	{
		return;
	}

	USequenceEvaluatorLibrary::SetSequence(Evaluator, StopClip);
	USequenceEvaluatorLibrary::SetExplicitTime(Evaluator, 0.f);
	bStopClipFinished = false;
	AppliedStopClip = USequenceEvaluatorLibrary::GetSequence(Evaluator);
	++StopEntryCount;
}

void UBFPlayerAnimInstance::OnStopUpdate(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
	EAnimNodeReferenceConversionResult Result;
	const FSequenceEvaluatorReference Evaluator = USequenceEvaluatorLibrary::ConvertToSequenceEvaluator(Node, Result);
	if (Result != EAnimNodeReferenceConversionResult::Succeeded)
	{
		return;
	}

	if (StopDistanceRemaining > 0.f)
	{
		UAnimDistanceMatchingLibrary::DistanceMatchToTarget(Evaluator, StopDistanceRemaining, StopDistanceCurveName);
	}
	else
	{
		USequenceEvaluatorLibrary::AdvanceTime(Context, Evaluator, 1.f);
	}

	const UAnimSequenceBase* Clip = USequenceEvaluatorLibrary::GetSequence(Evaluator);
	AppliedStopTime = USequenceEvaluatorLibrary::GetAccumulatedTime(Evaluator);
	bStopClipFinished = !Clip || AppliedStopTime >= Clip->GetPlayLength() - StopToIdleBlendSeconds;
}

void UBFPlayerAnimInstance::UpdateLockOnStrafeClip(const APawn* Pawn)
{
	const ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(Pawn);
	const UBFPlayerMovementSettings* Settings = Player ? Player->MovementSettings.Get() : nullptr;
	if (!Settings)
	{
		LockOnClipDirection = Direction;
		OrientationWarpAngle = 0.f;
		return;
	}

	LockOnClipDirection = BFPlayerMovementRules::SelectLockOnStrafeClipDirection(Direction, LockOnClipDirection,
		Settings->LockOnStrafeSideClipAngle, Settings->LockOnStrafeBackClipAngle, Settings->LockOnStrafeClipHysteresis);
	OrientationWarpAngle = BFPlayerMovementRules::GetOrientationWarpAngle(Direction, LockOnClipDirection);
}
