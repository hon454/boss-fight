#include "Tests/BFTestAttackRules.h"

#if WITH_EDITOR

namespace BFTestAttackRules
{
	namespace
	{
		TOptional<EBFHitDirection> ParseDirection(const FString& Text, bool& bOutRotate)
		{
			bOutRotate = false;
			if (Text.Equals(TEXT("front"), ESearchCase::IgnoreCase))
			{
				return EBFHitDirection::Front;
			}
			if (Text.Equals(TEXT("back"), ESearchCase::IgnoreCase))
			{
				return EBFHitDirection::Back;
			}
			if (Text.Equals(TEXT("left"), ESearchCase::IgnoreCase))
			{
				return EBFHitDirection::Left;
			}
			if (Text.Equals(TEXT("right"), ESearchCase::IgnoreCase))
			{
				return EBFHitDirection::Right;
			}
			if (Text.Equals(TEXT("rotate"), ESearchCase::IgnoreCase))
			{
				bOutRotate = true;
				return EBFHitDirection::Front;
			}
			return {};
		}

		TOptional<EBFGuardHitSize> ParseGuardHitSize(const FString& Text)
		{
			if (Text.Equals(TEXT("small"), ESearchCase::IgnoreCase))
			{
				return EBFGuardHitSize::Small;
			}
			if (Text.Equals(TEXT("large"), ESearchCase::IgnoreCase))
			{
				return EBFGuardHitSize::Large;
			}
			return {};
		}

		TOptional<EBFHitGrade> ParseHitGrade(const FString& Text)
		{
			for (const EBFHitGrade Grade : { EBFHitGrade::Stagger, EBFHitGrade::SmallBlow, EBFHitGrade::LargeBlow, EBFHitGrade::Faceplant })
			{
				if (Text.Equals(StaticEnum<EBFHitGrade>()->GetNameStringByValue(static_cast<int64>(Grade)), ESearchCase::IgnoreCase))
				{
					return Grade;
				}
			}
			return {};
		}

		TOptional<float> ParseNonNegative(const FString& Text)
		{
			if (!Text.IsNumeric())
			{
				return {};
			}
			const float Value = FCString::Atof(*Text);
			return Value >= 0.f ? TOptional<float>(Value) : TOptional<float>();
		}

		TOptional<float> ParsePositive(const FString& Text)
		{
			if (!Text.IsNumeric())
			{
				return {};
			}
			const float Value = FCString::Atof(*Text);
			return Value > 0.f ? TOptional<float>(Value) : TOptional<float>();
		}
	}

	TOptional<FBFTestAttackCommand> ParseCommand(const TArray<FString>& Args)
	{
		FBFTestAttackCommand Command;
		if (Args.IsEmpty() || (Args.Num() == 1 && Args[0].Equals(TEXT("off"), ESearchCase::IgnoreCase)))
		{
			return Command;
		}
		if (Args.Num() > 6)
		{
			return {};
		}
		Command.bOff = false;
		if (Args.Num() > 0)
		{
			const TOptional<float> Interval = ParsePositive(Args[0]);
			if (!Interval)
			{
				return {};
			}
			Command.IntervalSeconds = *Interval;
		}
		if (Args.Num() > 1)
		{
			const TOptional<float> Power = ParsePositive(Args[1]);
			if (!Power)
			{
				return {};
			}
			Command.AttackPower = *Power;
		}
		if (Args.Num() > 2)
		{
			const TOptional<EBFHitDirection> Direction = ParseDirection(Args[2], Command.bRotate);
			if (!Direction)
			{
				return {};
			}
			Command.Direction = *Direction;
		}
		if (Args.Num() > 3)
		{
			const TOptional<float> Cost = ParseNonNegative(Args[3]);
			if (!Cost)
			{
				return {};
			}
			Command.GuardStaminaCost = *Cost;
		}
		if (Args.Num() > 4)
		{
			const TOptional<EBFGuardHitSize> Size = ParseGuardHitSize(Args[4]);
			if (!Size)
			{
				return {};
			}
			Command.GuardHitSize = *Size;
		}
		if (Args.Num() > 5)
		{
			const TOptional<EBFHitGrade> Grade = ParseHitGrade(Args[5]);
			if (!Grade)
			{
				return {};
			}
			Command.HitGrade = *Grade;
		}
		return Command;
	}

	EBFHitDirection GetNextDirection(EBFHitDirection Direction)
	{
		switch (Direction)
		{
		case EBFHitDirection::Front:
			return EBFHitDirection::Right;
		case EBFHitDirection::Right:
			return EBFHitDirection::Back;
		case EBFHitDirection::Back:
			return EBFHitDirection::Left;
		default:
			return EBFHitDirection::Front;
		}
	}

	FVector GetDirectionVector(EBFHitDirection Direction)
	{
		switch (Direction)
		{
		case EBFHitDirection::Back:
			return FVector(-1.f, 0.f, 0.f);
		case EBFHitDirection::Left:
			return FVector(0.f, -1.f, 0.f);
		case EBFHitDirection::Right:
			return FVector(0.f, 1.f, 0.f);
		default:
			return FVector(1.f, 0.f, 0.f);
		}
	}

	FBFTestAttackPlacement MakePlacement(EBFHitDirection Direction, float Distance, const FVector& ChestOffset)
	{
		FBFTestAttackPlacement Placement;
		Placement.AttackerOffset = GetDirectionVector(Direction) * Distance;
		Placement.SweepStart = ChestOffset - Placement.AttackerOffset;
		Placement.SweepEnd = Placement.SweepStart;
		return Placement;
	}
}

#endif
