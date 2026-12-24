#include "BFTuningValues.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "GameplayEffect.h"

namespace BFTuningValues
{
	UAbilitySystemComponent* FindAbilitySystem(const AActor* Actor)
	{
		return Actor ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor) : nullptr;
	}

	bool IsDead(const UAbilitySystemComponent& ASC)
	{
		return ASC.HasMatchingGameplayTag(BFGameplayTags::State_Dead) || ASC.GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()) <= 0.f;
	}

	void SetMax(UAbilitySystemComponent& ASC, const FGameplayAttribute& Max, const FGameplayAttribute& Current, float NewMax)
	{
		if (!ASC.HasAttributeSetForAttribute(Max))
		{
			return;
		}
		const float OldMax = ASC.GetNumericAttribute(Max);
		const float OldCurrent = ASC.GetNumericAttribute(Current);
		ASC.SetNumericAttributeBase(Max, NewMax);
		// Stamina can be below 0 after a costly action. That debt is no share of the maximum.
		if (OldMax > 0.f && OldCurrent > 0.f)
		{
			ASC.SetNumericAttributeBase(Current, OldCurrent / OldMax * NewMax);
		}
	}

	bool SetHP(UAbilitySystemComponent& ASC, float NewHP)
	{
		if (!ASC.HasAttributeSetForAttribute(UBFCombatAttributeSet::GetHPAttribute()) || IsDead(ASC))
		{
			return false;
		}
		ASC.SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), FMath::Max(NewHP, 1.f));
		return true;
	}

	bool SetStamina(UAbilitySystemComponent& ASC, float NewStamina)
	{
		if (!ASC.HasAttributeSetForAttribute(UBFPlayerAttributeSet::GetStaminaAttribute()) || IsDead(ASC))
		{
			return false;
		}
		ASC.SetNumericAttributeBase(UBFPlayerAttributeSet::GetStaminaAttribute(), FMath::Max(NewStamina, 0.f));
		return true;
	}

	void Kill(UAbilitySystemComponent& ASC)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), UGameplayEffect::StaticClass(), TEXT("GE_Cheat_Kill")));
		Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
		FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = UBFCombatAttributeSet::GetHPAttribute();
		Modifier.ModifierOp = EGameplayModOp::Override;
		Modifier.ModifierMagnitude = FScalableFloat(0.f);
		ASC.ApplyGameplayEffectToSelf(Effect, 1.f, ASC.MakeEffectContext());
	}
}
