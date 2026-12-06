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
