#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFBossAttributeSet.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "GameplayEffect.h"

namespace BFTestAttributeData
{
	inline void AddModifier(UGameplayEffect& Effect, const FGameplayAttribute& Attribute, EGameplayModOp::Type Op, const FGameplayEffectModifierMagnitude& Magnitude)
	{
		FGameplayModifierInfo& Info = Effect.Modifiers.AddDefaulted_GetRef();
		Info.Attribute = Attribute;
		Info.ModifierOp = Op;
		Info.ModifierMagnitude = Magnitude;
	}

	inline void AddOverride(UGameplayEffect& Effect, const FGameplayAttribute& Attribute, float Value)
	{
		AddModifier(Effect, Attribute, EGameplayModOp::Override, FGameplayEffectModifierMagnitude(FScalableFloat(Value)));
	}

	inline UGameplayEffect* MakeEffect(EGameplayEffectDurationType Duration)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage(), NAME_None, RF_Transient);
		Effect->DurationPolicy = Duration;
		return Effect;
	}

	inline UGameplayEffect* MakePlayerInitEffect()
	{
		UGameplayEffect* Effect = MakeEffect(EGameplayEffectDurationType::Instant);
		AddOverride(*Effect, UBFCombatAttributeSet::GetMaxHPAttribute(), 700.f);
		AddOverride(*Effect, UBFPlayerAttributeSet::GetMaxStaminaAttribute(), 110.f);
		AddOverride(*Effect, UBFCombatAttributeSet::GetAttackPowerAttribute(), 100.f);
		AddOverride(*Effect, UBFCombatAttributeSet::GetPoiseAttribute(), 30.f);
		AddOverride(*Effect, UBFCombatAttributeSet::GetDamageNegationPhysicalAttribute(), 0.1f);
		AddOverride(*Effect, UBFCombatAttributeSet::GetDamageNegationFireAttribute(), 0.05f);
		return Effect;
	}

	inline UGameplayEffect* MakeBossInitEffect()
	{
		UGameplayEffect* Effect = MakeEffect(EGameplayEffectDurationType::Instant);
		AddOverride(*Effect, UBFCombatAttributeSet::GetMaxHPAttribute(), 10000.f);
		AddOverride(*Effect, UBFCombatAttributeSet::GetAttackPowerAttribute(), 150.f);
		AddOverride(*Effect, UBFCombatAttributeSet::GetPoiseAttribute(), 200.f);
		AddOverride(*Effect, UBFCombatAttributeSet::GetDamageNegationPhysicalAttribute(), 0.2f);
		AddOverride(*Effect, UBFCombatAttributeSet::GetDamageNegationFireAttribute(), 0.4f);
		AddOverride(*Effect, UBFBossAttributeSet::GetMaxStanceAttribute(), 300.f);
		return Effect;
	}

	inline float GetOverrideValue(const UGameplayEffect& Effect, const FGameplayAttribute& Attribute)
	{
		for (const FGameplayModifierInfo& Info : Effect.Modifiers)
		{
			float Value = 0.f;
			if (Info.Attribute == Attribute && Info.ModifierMagnitude.GetStaticMagnitudeIfPossible(1.f, Value))
			{
				return Value;
			}
		}
		return TNumericLimits<float>::Lowest();
	}
}

#endif
