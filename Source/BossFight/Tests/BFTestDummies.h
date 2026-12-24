#pragma once

#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "Character/BFTrainingDummy.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/BFTestWorld.h"

// Dummies that stand at their places, so that one play of an attack shows which places it hits. An attack counts its hits for each target on its own.
template <typename DummyType = ABFTrainingDummy>
class TBFTestDummies
{
public:
	DummyType& Add(FBFTestWorld& World, const FVector& Place)
	{
		DummyType* Body = World.Spawn<DummyType>();
		check(Body);
		Body->GetCharacterMovement()->GravityScale = 0.f;
		Body->GetAbilitySystemComponent()->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), FullHP);
		Body->GetAbilitySystemComponent()->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), FullHP);
		Dummies.Add({ Body, Place, FullHP });
		Body->SetActorLocation(Place);
		return *Body;
	}

	int32 Num() const { return Dummies.Num(); }
	const DummyType& Get(int32 Index) const { return *Dummies[Index].Body; }
	void Move(int32 Index, const FVector& Place) { Dummies[Index].Place = Place; }

	// Call before each tick. The dragon's body does not push the dummies.
	void HoldPlaces()
	{
		for (const FDummy& Dummy : Dummies)
		{
			Dummy.Body->SetActorLocation(Dummy.Place);
		}
	}

	// Call after each tick. Tells the dummies that lost HP in it.
	void ReadHits(TFunctionRef<void(int32 Index)> OnHit)
	{
		for (int32 Index = 0; Index < Dummies.Num(); ++Index)
		{
			const float HP = Dummies[Index].Body->GetAbilitySystemComponent()->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
			if (HP < Dummies[Index].HP)
			{
				OnHit(Index);
			}
			Dummies[Index].HP = HP;
		}
	}

private:
	static constexpr float FullHP = 100000.f;

	struct FDummy
	{
		DummyType* Body = nullptr;
		FVector Place = FVector::ZeroVector;
		float HP = 0.f;
	};
	TArray<FDummy> Dummies;
};

#endif
