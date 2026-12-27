#include "Combat/BFLockOnTargeting.h"

#include "BossFight.h"
#include "Combat/BFTargetable.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"

namespace BFLockOnTargeting
{

int32 SelectTarget(const FBFLockOnQuery& Query, TConstArrayView<FVector> PointLocations)
{
	const FVector ViewDirection = Query.ViewDirection.GetSafeNormal();
	int32 BestIndex = INDEX_NONE;
	float BestAngle = 0.f;
	float BestDistanceSquared = 0.f;

	for (int32 Index = 0; Index < PointLocations.Num(); ++Index)
	{
		const FVector& Point = PointLocations[Index];
		const float DistanceSquared = FVector::DistSquared(Query.PlayerLocation, Point);
		if (DistanceSquared > FMath::Square(Query.MaxDistance))
		{
			continue;
		}

		const FVector ToPoint = (Point - Query.ViewLocation).GetSafeNormal();
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(ViewDirection, ToPoint), -1.f, 1.f)));
		if (Angle > Query.MaxViewAngleDegrees)
		{
			continue;
		}

		const bool bSameAngle = BestIndex != INDEX_NONE && FMath::IsNearlyEqual(Angle, BestAngle);
		const bool bBetter = BestIndex == INDEX_NONE
			|| (!bSameAngle && Angle < BestAngle)
			|| (bSameAngle && DistanceSquared < BestDistanceSquared);
		if (bBetter)
		{
			BestIndex = Index;
			BestAngle = Angle;
			BestDistanceSquared = DistanceSquared;
		}
	}
	return BestIndex;
}

bool IsBeyondBreakDistance(const FVector& PlayerLocation, const FVector& PointLocation, float BreakDistance)
{
	return FVector::DistSquared(PlayerLocation, PointLocation) > FMath::Square(BreakDistance);
}

float TurnYawToward(float CurrentYaw, float TargetYaw, float TurnSpeed, float DeltaSeconds)
{
	const float Delta = FMath::FindDeltaAngleDegrees(CurrentYaw, TargetYaw);
	const float Alpha = 1.f - FMath::Exp(-TurnSpeed * DeltaSeconds);
	return FRotator::NormalizeAxis(CurrentYaw + Delta * Alpha);
}

float GetYawDeadZoneFarAlpha(const FBFLockOnYawDeadZoneSettings& Settings, float HorizontalDistance)
{
	if (Settings.FarDistance <= Settings.CloseDistance)
	{
		return HorizontalDistance <= Settings.CloseDistance ? 0.f : 1.f;
	}
	return FMath::Clamp((HorizontalDistance - Settings.CloseDistance) / (Settings.FarDistance - Settings.CloseDistance), 0.f, 1.f);
}

float GetYawDeadZoneHalfWidth(const FBFLockOnYawDeadZoneSettings& Settings, float HorizontalDistance)
{
	return FMath::Lerp(Settings.CloseHalfWidth, Settings.FarHalfWidth, GetYawDeadZoneFarAlpha(Settings, HorizontalDistance));
}

float BlendTowardFar(float CloseValue, float FarValue, float FarAlpha)
{
	return FarValue > 0.f ? FMath::Lerp(CloseValue, FarValue, FarAlpha) : CloseValue;
}

float GetOrbitYawRate(const FVector& PlayerLocation, const FVector& PlayerVelocity, const FVector& PointLocation)
{
	constexpr double MinDistanceSquared = 1.0;
	const FVector2D ToPoint(PointLocation - PlayerLocation);
	const double DistanceSquared = ToPoint.SizeSquared();
	if (DistanceSquared < MinDistanceSquared)
	{
		return 0.f;
	}
	const double RadiansPerSecond = (ToPoint.Y * PlayerVelocity.X - ToPoint.X * PlayerVelocity.Y) / DistanceSquared;
	return static_cast<float>(FMath::RadiansToDegrees(RadiansPerSecond));
}

float LimitYawRate(float DesiredRate, float PreviousRate, float MaxAcceleration, float MaxRate, float DeltaSeconds)
{
	float Allowed = TNumericLimits<float>::Max();
	if (MaxAcceleration > 0.f)
	{
		const float Base = DesiredRate * PreviousRate > 0.f ? FMath::Abs(PreviousRate) : 0.f;
		Allowed = Base + MaxAcceleration * DeltaSeconds;
	}
	if (MaxRate > 0.f)
	{
		Allowed = FMath::Min(Allowed, MaxRate);
	}
	return FMath::Sign(DesiredRate) * FMath::Min(FMath::Abs(DesiredRate), Allowed);
}

bool IsInsideYawDeadZone(double ScreenX, float CenterX, float HalfWidth)
{
	return FMath::Abs(ScreenX - CenterX) <= HalfWidth;
}

float GetYawDeadZoneEngagement(double ScreenX, float CenterX, float HalfWidth, float SoftWidth)
{
	const double Outside = FMath::Abs(ScreenX - CenterX) - HalfWidth;
	if (Outside <= 0.0)
	{
		return 0.f;
	}
	return SoftWidth > 0.f ? static_cast<float>(FMath::Min(Outside / SoftWidth, 1.0)) : 1.f;
}

float GetYawDeadZoneEngagement(const TOptional<double>& ScreenX, float CenterX, float HalfWidth, float SoftWidth)
{
	return ScreenX.IsSet() ? GetYawDeadZoneEngagement(ScreenX.GetValue(), CenterX, HalfWidth, SoftWidth) : 1.f;
}

float StepControlYaw(const FBFLockOnControlYawQuery& Query)
{
	if (!Query.FacingYaw.IsSet())
	{
		return Query.CurrentYaw;
	}
	const float Engagement = GetYawDeadZoneEngagement(Query.PointScreenX, Query.DeadZoneCenterX, Query.DeadZoneHalfWidth, Query.DeadZoneSoftWidth);
	const float LedYaw = FRotator::NormalizeAxis(Query.CurrentYaw + Query.LeadDegreesPerSecond * Query.DeltaSeconds);
	if (Engagement <= 0.f)
	{
		return LedYaw;
	}
	return TurnYawToward(LedYaw, Query.FacingYaw.GetValue(), Query.TurnSpeed * Engagement, Query.DeltaSeconds);
}

int32 SelectSwitchPoint(const FBFLockOnSwitchQuery& Query, TConstArrayView<FVector> PointLocations, int32 CurrentIndex, EBFLockOnSwitchDirection Direction)
{
	if (Direction == EBFLockOnSwitchDirection::None || !PointLocations.IsValidIndex(CurrentIndex))
	{
		return INDEX_NONE;
	}

	constexpr float MinViewDepth = 1.f;
	constexpr float MinScreenOffset = 1.e-3f;
	const auto ScreenX = [&Query](const FVector& Point, float& OutX)
	{
		const FVector Local = Query.ViewRotation.UnrotateVector(Point - Query.ViewLocation);
		if (Local.X < MinViewDepth)
		{
			return false;
		}
		OutX = Local.Y / Local.X;
		return true;
	};

	float CurrentX = 0.f;
	if (!ScreenX(PointLocations[CurrentIndex], CurrentX))
	{
		return INDEX_NONE;
	}

	const float Sign = static_cast<float>(static_cast<int8>(Direction));
	int32 BestIndex = INDEX_NONE;
	float BestOffset = 0.f;
	float BestDistanceSquared = 0.f;
	for (int32 Index = 0; Index < PointLocations.Num(); ++Index)
	{
		if (Index == CurrentIndex)
		{
			continue;
		}
		const FVector& Point = PointLocations[Index];
		const float DistanceSquared = FVector::DistSquared(Query.PlayerLocation, Point);
		if (DistanceSquared > FMath::Square(Query.MaxDistance))
		{
			continue;
		}
		float X = 0.f;
		if (!ScreenX(Point, X))
		{
			continue;
		}
		const float Offset = (X - CurrentX) * Sign;
		if (Offset <= MinScreenOffset)
		{
			continue;
		}
		const bool bSameOffset = BestIndex != INDEX_NONE && FMath::IsNearlyEqual(Offset, BestOffset);
		const bool bBetter = BestIndex == INDEX_NONE
			|| (!bSameOffset && Offset < BestOffset)
			|| (bSameOffset && DistanceSquared < BestDistanceSquared);
		if (bBetter)
		{
			BestIndex = Index;
			BestOffset = Offset;
			BestDistanceSquared = DistanceSquared;
		}
	}
	return BestIndex;
}

namespace
{
	bool IsWithinSwitchInterval(const FBFLockOnSwitchInputState& State, const FBFLockOnSwitchInputSettings& Settings, double Now)
	{
		return State.LastSwitchTime.IsSet() && Now - State.LastSwitchTime.GetValue() < Settings.IntervalSeconds;
	}

	FBFLockOnSwitchInputResult MakeSwitchResult(const FBFLockOnSwitchInputState& State, const FBFLockOnSwitchInputSettings& Settings, float Value, double Now)
	{
		FBFLockOnSwitchInputResult Result;
		if (IsWithinSwitchInterval(State, Settings, Now))
		{
			Result.bBlockedByInterval = true;
			return Result;
		}
		Result.Direction = Value > 0.f ? EBFLockOnSwitchDirection::Right : EBFLockOnSwitchDirection::Left;
		return Result;
	}
}

FBFLockOnSwitchInputResult EvaluateStickSwitchInput(FBFLockOnSwitchInputState& State, const FBFLockOnSwitchInputSettings& Settings, float StickX, double Now)
{
	const float Tilt = FMath::Abs(StickX);
	if (Tilt < Settings.StickRearmThreshold)
	{
		State.bStickArmed = true;
		return FBFLockOnSwitchInputResult();
	}
	if (Tilt < Settings.StickThreshold || !State.bStickArmed)
	{
		return FBFLockOnSwitchInputResult();
	}
	State.bStickArmed = false;
	return MakeSwitchResult(State, Settings, StickX, Now);
}

FBFLockOnSwitchInputResult EvaluateMouseSwitchInput(FBFLockOnSwitchInputState& State, const FBFLockOnSwitchInputSettings& Settings, float YawDegrees, double Now)
{
	const double WindowStart = Now - Settings.MouseWindowSeconds;
	State.MouseSamples.RemoveAll([WindowStart](const FBFLockOnMouseSwitchSample& Sample) { return Sample.Time < WindowStart; });
	State.MouseSamples.Add({ Now, YawDegrees });

	float Sum = 0.f;
	for (const FBFLockOnMouseSwitchSample& Sample : State.MouseSamples)
	{
		Sum += Sample.YawDegrees;
	}
	if (FMath::Abs(Sum) < Settings.MouseYawDegrees)
	{
		return FBFLockOnSwitchInputResult();
	}
	State.MouseSamples.Reset();
	return MakeSwitchResult(State, Settings, Sum, Now);
}

void MarkSwitched(FBFLockOnSwitchInputState& State, double Now)
{
	State.LastSwitchTime = Now;
	State.bStickArmed = false;
	State.MouseSamples.Reset();
}

const USkeletalMeshComponent* FindPointMesh(const AActor& Target, FName BoneName)
{
	if (BoneName.IsNone())
	{
		return nullptr;
	}
	// A character may carry a second skeletal mesh, like the boss's floor shadow.
	const ACharacter* Character = Cast<ACharacter>(&Target);
	const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : Target.FindComponentByClass<USkeletalMeshComponent>();
	return Mesh && Mesh->GetBoneIndex(BoneName) != INDEX_NONE ? Mesh : nullptr;
}

bool IsMissingBone(const AActor& Target, FName BoneName)
{
	return !BoneName.IsNone() && !FindPointMesh(Target, BoneName);
}

FVector GetPointLocation(const AActor& Target, FName BoneName)
{
	const USkeletalMeshComponent* Mesh = FindPointMesh(Target, BoneName);
	if (!Mesh)
	{
		return Target.GetActorLocation();
	}
	const FVector Location = Mesh->GetBoneLocation(BoneName);
	const IBFTargetable* Targetable = Cast<IBFTargetable>(&Target);
	return Targetable ? Targetable->SteadyLockOnPoint(BoneName, Location) : Location;
}

TOptional<float> GetFacingYaw(const FVector& PlayerLocation, const FVector& PointLocation, float MinHorizontalDistance)
{
	const FVector2D Horizontal(PointLocation.X - PlayerLocation.X, PointLocation.Y - PlayerLocation.Y);
	if (Horizontal.Size() < MinHorizontalDistance || Horizontal.IsNearlyZero())
	{
		return TOptional<float>();
	}
	return FMath::RadiansToDegrees(FMath::Atan2(Horizontal.Y, Horizontal.X));
}

FVector ResolvePointLocation(const AActor& Target, FName BoneName, TSet<TPair<FObjectKey, FName>>& WarnedMissingBones)
{
	if (IsMissingBone(Target, BoneName))
	{
		bool bAlreadyWarned = false;
		WarnedMissingBones.Add(TPair<FObjectKey, FName>(FObjectKey(&Target), BoneName), &bAlreadyWarned);
		if (!bAlreadyWarned)
		{
			UE_LOG(LogBossFight, Warning, TEXT("BFLockOn point bone missing target=%s bone=%s; using the actor location"), *Target.GetName(), *BoneName.ToString());
		}
	}
	return GetPointLocation(Target, BoneName);
}

}
