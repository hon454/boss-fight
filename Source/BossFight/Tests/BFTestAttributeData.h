#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFBossAttributeSet.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Curves/RichCurve.h"
#include "Engine/CurveTable.h"
#include "GameplayEffect.h"

namespace BFTestAttributeData
{
	inline const FName VigorToMaxHPRow(TEXT("Test.VigorToMaxHP"));
	inline const FName EnduranceToMaxStaminaRow(TEXT("Test.EnduranceToMaxStamina"));

	struct FCurveKey
	{
		float Time;
		float Value;
	};

	inline UCurveTable* MakeScalingCurveTable()
	{
		static const FCurveKey VigorKeys[] = { { 1.f, 300.f }, { 20.f, 700.f }, { 99.f, 2000.f } };
		static const FCurveKey EnduranceKeys[] = { { 1.f, 80.f }, { 15.f, 110.f }, { 99.f, 170.f } };

		UCurveTable* Table = NewObject<UCurveTable>(GetTransientPackage(), NAME_None, RF_Transient);
		FRichCurve& VigorCurve = Table->AddRichCurve(VigorToMaxHPRow);
		for (const FCurveKey& Key : VigorKeys)
		{
			VigorCurve.AddKey(Key.Time, Key.Value);
		}
		FRichCurve& EnduranceCurve = Table->AddRichCurve(EnduranceToMaxStaminaRow);
		for (const FCurveKey& Key : EnduranceKeys)
		{
			EnduranceCurve.AddKey(Key.Time, Key.Value);
		}
		return Table;
	}

	inline const FRealCurve& GetCurve(const UCurveTable& Table, FName Row)
	{
		return *Table.FindCurve(Row, TEXT("BFTestAttributeData"));
	}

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
		AddOverride(*Effect, UBFPlayerAttributeSet::GetVigorAttribute(), 20.f);
		AddOverride(*Effect, UBFPlayerAttributeSet::GetEnduranceAttribute(), 15.f);
		AddOverride(*Effect, UBFPlayerAttributeSet::GetStrengthAttribute(), 16.f);
		AddOverride(*Effect, UBFPlayerAttributeSet::GetDexterityAttribute(), 12.f);
		AddOverride(*Effect, UBFCombatAttributeSet::GetAttackPowerAttribute(), 100.f);
		AddOverride(*Effect, UBFCombatAttributeSet::GetPoiseAttribute(), 30.f);
		AddOverride(*Effect, UBFCombatAttributeSet::GetDamageNegationPhysicalAttribute(), 0.1f);
		AddOverride(*Effect, UBFCombatAttributeSet::GetDamageNegationFireAttribute(), 0.05f);
		return Effect;
	}

	inline FAttributeBasedFloat MakeCurveLookup(const FGameplayAttribute& Backing, UCurveTable* Table, FName Row)
	{
		FAttributeBasedFloat Lookup;
		Lookup.Coefficient = FScalableFloat(1.f);
		Lookup.BackingAttribute = FGameplayEffectAttributeCaptureDefinition(Backing, EGameplayEffectAttributeCaptureSource::Target, false);
		Lookup.AttributeCurve.CurveTable = Table;
		Lookup.AttributeCurve.RowName = Row;
		return Lookup;
	}

	inline UGameplayEffect* MakePlayerScalingEffect(UCurveTable* Table)
	{
		UGameplayEffect* Effect = MakeEffect(EGameplayEffectDurationType::Infinite);
		AddModifier(*Effect, UBFCombatAttributeSet::GetMaxHPAttribute(), EGameplayModOp::Override,
			FGameplayEffectModifierMagnitude(MakeCurveLookup(UBFPlayerAttributeSet::GetVigorAttribute(), Table, VigorToMaxHPRow)));
		AddModifier(*Effect, UBFPlayerAttributeSet::GetMaxStaminaAttribute(), EGameplayModOp::Override,
			FGameplayEffectModifierMagnitude(MakeCurveLookup(UBFPlayerAttributeSet::GetEnduranceAttribute(), Table, EnduranceToMaxStaminaRow)));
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
