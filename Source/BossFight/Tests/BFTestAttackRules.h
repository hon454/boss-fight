#pragma once

#if WITH_EDITOR

#include "Combat/BFAttackDefinition.h"
#include "Combat/BFHitDirection.h"
#include "Combat/BFHitGrade.h"
#include "CoreMinimal.h"

namespace BFTestAttackRules
{
	constexpr float AttackerDistance = 200.f;
	constexpr float ChestHeight = 30.f;
	constexpr float SweepRadius = 40.f;
	constexpr const TCHAR* ChestBoneName = TEXT("spine_04");
	constexpr float AttackPower = 100.f;
	constexpr float GuardStaminaCost = 30.f;
	constexpr float IntervalSeconds = 2.f;
	constexpr float DebugDrawSeconds = 1.f;

	struct FBFTestAttackCommand
	{
		bool bOff = true;
		float IntervalSeconds = BFTestAttackRules::IntervalSeconds;
		float AttackPower = BFTestAttackRules::AttackPower;
		bool bRotate = false;
		EBFHitDirection Direction = EBFHitDirection::Front;
		float GuardStaminaCost = BFTestAttackRules::GuardStaminaCost;
		EBFGuardHitSize GuardHitSize = EBFGuardHitSize::Small;
		EBFHitGrade HitGrade = EBFHitGrade::Stagger;
	};

	struct FBFTestAttackPlacement
	{
		FVector AttackerOffset = FVector::ZeroVector;
		FVector SweepStart = FVector::ZeroVector;
		FVector SweepEnd = FVector::ZeroVector;
	};

	TOptional<FBFTestAttackCommand> ParseCommand(const TArray<FString>& Args);
	EBFHitDirection GetNextDirection(EBFHitDirection Direction);
	FVector GetDirectionVector(EBFHitDirection Direction);
	FBFTestAttackPlacement MakePlacement(EBFHitDirection Direction, float Distance, const FVector& ChestOffset);
}

#endif
