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

	float GetTurnInPlaceSeconds(float Angle, const FBFTurnInPlaceSettings& Settings)
	{
		return FMath::GetMappedRangeValueClamped(FVector2f(90.f, 180.f), FVector2f(Settings.QuarterTurnSeconds, Settings.HalfTurnSeconds), FMath::Abs(Angle));
	}

	void AdvanceSprintStopHold(FBFSprintStopHold& Hold, const FBFTurnInPlaceSettings& Settings, const FBFSprintStopInput& Input, float DeltaSeconds)
	{
		if (Input.bSprinting)
		{
			Hold.bFacesSprint = true;
			Hold.SecondsLeft.Reset();
			return;
		}
		if (!Input.bCanTurn || Input.bGuarding)
		{
			Hold = FBFSprintStopHold();
			return;
		}
		if (Input.bHasMoveInput)
		{
			Hold.bFacesSprint = Hold.bFacesSprint && FMath::Abs(Input.AngleOff) >= Settings.StartAngle;
			Hold.SecondsLeft.Reset();
			return;
		}
		if (Hold.bFacesSprint)
		{
			Hold.bFacesSprint = false;
			if (FMath::Abs(Input.AngleOff) >= Settings.StartAngle)
			{
				Hold.SecondsLeft = Settings.SprintStopDelaySeconds;
			}
			return;
		}
		if (Hold.SecondsLeft.IsSet())
		{
			Hold.SecondsLeft = Hold.SecondsLeft.GetValue() - DeltaSeconds;
			if (Hold.SecondsLeft.GetValue() <= UE_KINDA_SMALL_NUMBER)
			{
				Hold.SecondsLeft.Reset();
			}
		}
	}

	float StepTurnInPlace(FBFTurnInPlace& Turn, const FBFTurnInPlaceSettings& Settings, float CurrentYaw, const TOptional<float>& TargetYaw, bool bHeld, float DeltaSeconds)
	{
		const float AngleOff = TargetYaw.IsSet() ? FMath::FindDeltaAngleDegrees(CurrentYaw, TargetYaw.GetValue()) : 0.f;
		if (!Turn.bPlaying)
		{
			if (bHeld || !TargetYaw.IsSet() || FMath::Abs(AngleOff) < Settings.StartAngle)
			{
				return CurrentYaw;
			}
			Turn.bPlaying = true;
			Turn.bRight = AngleOff > 0.f;
			Turn.bHalfTurn = FMath::Abs(AngleOff) >= Settings.HalfTurnClipAngle;
			Turn.Angle = FMath::Abs(AngleOff);
			Turn.TurnSeconds = GetTurnInPlaceSeconds(AngleOff, Settings);
			Turn.Seconds = 0.f;
			return CurrentYaw;
		}

		float NewYaw = CurrentYaw;
		const float TurnSecondsLeft = Turn.TurnSeconds - Turn.Seconds;
		if (TurnSecondsLeft > 0.f)
		{
			// A target that passes behind the back does not turn the step round.
			const bool bPassedBehind = FMath::Abs(AngleOff) > 90.f && (AngleOff > 0.f) != Turn.bRight;
			const float AngleLeft = bPassedBehind ? AngleOff + (Turn.bRight ? 360.f : -360.f) : AngleOff;
			NewYaw = FRotator::NormalizeAxis(CurrentYaw + AngleLeft * FMath::Min(DeltaSeconds / TurnSecondsLeft, 1.f));
		}
		Turn.Seconds += DeltaSeconds;
		if (Turn.Seconds >= Settings.ClipSeconds - UE_KINDA_SMALL_NUMBER)
		{
			Turn = FBFTurnInPlace();
		}
		return NewYaw;
	}

	float GetTurnInPlaceClipTime(const FBFTurnInPlace& Turn, float ClipSeconds, float ClipTurnEnd, float ClipLength)
	{
		if (Turn.Seconds < Turn.TurnSeconds)
		{
			return ClipTurnEnd * Turn.Seconds / Turn.TurnSeconds;
		}
		const float SettleSeconds = ClipSeconds - Turn.TurnSeconds;
		const float Settled = SettleSeconds > 0.f ? FMath::Min((Turn.Seconds - Turn.TurnSeconds) / SettleSeconds, 1.f) : 1.f;
		return FMath::InterpEaseOut(ClipTurnEnd, ClipLength, Settled, 2.f);
	}

	float GetTurnInPlacePoseWeight(const FBFTurnInPlace& Turn)
	{
		return Turn.bPlaying ? FMath::Min(Turn.Angle / (Turn.bHalfTurn ? 180.f : 90.f), 1.f) : 0.f;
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
