#include "Character/BFPlayerMovementRules.h"

#include "AbilitySystem/BFGameplayTags.h"

namespace BFPlayerMovementRules
{
	bool HasMoveInput(const FVector2D& MoveInput)
	{
		return !MoveInput.IsNearlyZero();
	}

	bool IsWalkInput(const FVector2D& MoveInput, float WalkInputThreshold)
	{
		return HasMoveInput(MoveInput) && MoveInput.Size() < WalkInputThreshold;
	}

	bool ShouldWalk(bool bWalkHeld, const FVector2D& MoveInput, float WalkInputThreshold)
	{
		return HasMoveInput(MoveInput) && (bWalkHeld || IsWalkInput(MoveInput, WalkInputThreshold));
	}

	bool IsMoving(float GroundSpeed, float MoveSpeedThreshold)
	{
		return GroundSpeed > MoveSpeedThreshold;
	}

	float SelectMaxWalkSpeed(bool bSprinting, bool bLockedOn, bool bWalkInput, bool bForceWalk, const FBFMaxWalkSpeeds& Speeds)
	{
		if (bForceWalk)
		{
			return bLockedOn ? Speeds.LockOnWalk : Speeds.Walk;
		}
		if (bSprinting)
		{
			return Speeds.Sprint;
		}
		if (bLockedOn)
		{
			return bWalkInput ? Speeds.LockOnWalk : Speeds.LockOnRun;
		}
		return bWalkInput ? Speeds.Walk : Speeds.Run;
	}

	FBFLocomotionTransitions SelectLocomotionTransitions(const FBFLocomotionTransitionInput& Input)
	{
		FBFLocomotionTransitions Transitions;
		Transitions.bShouldEnterMove = Input.bHasMoveIntent && IsMoving(Input.GroundSpeed, Input.MoveSpeedThreshold);
		Transitions.bShouldEnterStop = !Input.bHasMoveIntent && Input.bCanStop && IsMoving(Input.GroundSpeed, Input.StopSpeedThreshold);
		Transitions.bShouldEnterIdle = !Transitions.bShouldEnterMove && !Transitions.bShouldEnterStop;
		Transitions.bShouldLeaveStop = !Transitions.bShouldEnterMove && (Input.bStopClipFinished || !Input.bCanStop);
		return Transitions;
	}

	EBFLocomotionGait SelectLocomotionGait(float GroundSpeed, float WalkSpeed, float RunSpeed, float SprintSpeed)
	{
		if (GroundSpeed <= (WalkSpeed + RunSpeed) * 0.5f)
		{
			return EBFLocomotionGait::Walk;
		}
		return GroundSpeed <= (RunSpeed + SprintSpeed) * 0.5f ? EBFLocomotionGait::Run : EBFLocomotionGait::Sprint;
	}

	bool ShouldUseStopBraking(bool bHasMoveInput, bool bWasMovingByInput, bool bLockedOn, bool bDodging)
	{
		return !bHasMoveInput && bWasMovingByInput && !bLockedOn && !bDodging;
	}

	FBFBraking InterpolateStopBraking(float Speed, const FBFStopBrakingPoint& Walk, const FBFStopBrakingPoint& Run, const FBFStopBrakingPoint& Sprint)
	{
		if (Speed <= Walk.Speed)
		{
			return Walk.Braking;
		}
		if (Speed >= Sprint.Speed)
		{
			return Sprint.Braking;
		}

		const FBFStopBrakingPoint& Low = Speed <= Run.Speed ? Walk : Run;
		const FBFStopBrakingPoint& High = Speed <= Run.Speed ? Run : Sprint;
		const float Alpha = High.Speed > Low.Speed ? (Speed - Low.Speed) / (High.Speed - Low.Speed) : 1.f;
		FBFBraking Braking;
		Braking.Deceleration = FMath::Lerp(Low.Braking.Deceleration, High.Braking.Deceleration, Alpha);
		Braking.Friction = FMath::Lerp(Low.Braking.Friction, High.Braking.Friction, Alpha);
		return Braking;
	}

	bool IsSprintExhausted(bool bWasExhausted, bool bDodgeButtonHeld, float Stamina)
	{
		return bDodgeButtonHeld && (bWasExhausted || Stamina <= 0.f);
	}

	bool ShouldSprint(bool bLongHolding, bool bHasMoveInput, bool bExhausted)
	{
		return bLongHolding && bHasMoveInput && !bExhausted;
	}

	FGameplayTag SelectDodgeInputTag(bool bHasMoveInput)
	{
		return bHasMoveInput ? BFGameplayTags::InputTag_Dodge_DodgeRoll : BFGameplayTags::InputTag_Dodge_Backstep;
	}

	bool CanStartDodge(const FGameplayTagContainer& OwnedTags, const FGameplayTag& DodgeStateTag, const FGameplayTag& DodgeCancelWindowTag)
	{
		return !OwnedTags.HasTag(DodgeStateTag) || (DodgeCancelWindowTag.IsValid() && OwnedTags.HasTag(DodgeCancelWindowTag));
	}

	EBFDodgeRollDirection SelectLockOnDodgeRollDirection(float InputAngleFromTarget, float ForwardLimit, float SideLimit)
	{
		float Angle = FMath::UnwindDegrees(InputAngleFromTarget);
		if (Angle <= -180.f)
		{
			Angle = 180.f;
		}

		if (FMath::Abs(Angle) <= ForwardLimit)
		{
			return EBFDodgeRollDirection::Forward;
		}
		if (Angle > 0.f && Angle <= SideLimit)
		{
			return EBFDodgeRollDirection::Right;
		}
		if (Angle < 0.f && Angle >= -SideLimit)
		{
			return EBFDodgeRollDirection::Left;
		}
		return Angle > 0.f ? EBFDodgeRollDirection::BackRight : EBFDodgeRollDirection::BackLeft;
	}

	float GetDodgeRollDirectionYaw(EBFDodgeRollDirection Direction)
	{
		switch (Direction)
		{
		case EBFDodgeRollDirection::Right:
			return 90.f;
		case EBFDodgeRollDirection::Left:
			return -90.f;
		case EBFDodgeRollDirection::BackRight:
		case EBFDodgeRollDirection::BackLeft:
			return 180.f;
		default:
			return 0.f;
		}
	}

	float GetLockOnDodgeRollFacingYaw(float InputYaw, EBFDodgeRollDirection Direction)
	{
		return FMath::UnwindDegrees(InputYaw - GetDodgeRollDirectionYaw(Direction));
	}

	float StepLockOnFacingYaw(float CurrentYaw, const TOptional<float>& TargetYaw, float TurnRateYaw, float DeltaSeconds)
	{
		if (!TargetYaw.IsSet())
		{
			return CurrentYaw;
		}
		return FRotator::NormalizeAxis(FMath::FixedTurn(CurrentYaw, TargetYaw.GetValue(), TurnRateYaw * DeltaSeconds));
	}

	float SelectLockOnStrafeClipDirection(float MoveDirection, float CurrentClipDirection, float SideClipAngle, float BackClipAngle, float Hysteresis)
	{
		const float Angle = FMath::UnwindDegrees(MoveDirection);
		const float AbsAngle = FMath::Abs(Angle);
		const float AbsCurrent = FMath::Abs(FMath::UnwindDegrees(CurrentClipDirection));
		const bool bCurrentForward = AbsCurrent < 45.f;
		const bool bCurrentBack = AbsCurrent > 135.f;

		const float ForwardLimit = SideClipAngle + (bCurrentForward ? Hysteresis : -Hysteresis);
		const float BackLimit = BackClipAngle + (bCurrentBack ? -Hysteresis : Hysteresis);

		if (AbsAngle < ForwardLimit)
		{
			return 0.f;
		}
		if (AbsAngle >= BackLimit)
		{
			return 180.f;
		}
		return Angle >= 0.f ? 90.f : -90.f;
	}

	float GetOrientationWarpAngle(float MoveDirection, float ClipDirection)
	{
		return FMath::UnwindDegrees(MoveDirection - ClipDirection);
	}
}
