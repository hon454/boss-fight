#include "AbilitySystem/BFDamageExecution.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "BossFight.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageRules.h"

namespace
{
	const FGameplayEffectAttributeCaptureDefinition& AttackPowerCapture()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UBFCombatAttributeSet::GetAttackPowerAttribute(), EGameplayEffectAttributeCaptureSource::Source, true);
		return Definition;
	}

	const FGameplayEffectAttributeCaptureDefinition& PhysicalNegationCapture()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UBFCombatAttributeSet::GetDamageNegationPhysicalAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
		return Definition;
	}

	const FGameplayEffectAttributeCaptureDefinition& GuardedPhysicalNegationCapture()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UBFCombatAttributeSet::GetGuardedDamageNegationPhysicalAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
		return Definition;
	}

	const FGameplayEffectAttributeCaptureDefinition& FireNegationCapture()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UBFCombatAttributeSet::GetDamageNegationFireAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
		return Definition;
	}

	const FGameplayEffectAttributeCaptureDefinition& GuardedFireNegationCapture()
	{
		static const FGameplayEffectAttributeCaptureDefinition Definition(UBFCombatAttributeSet::GetGuardedDamageNegationFireAttribute(), EGameplayEffectAttributeCaptureSource::Target, false);
		return Definition;
	}
}

UBFDamageExecution::UBFDamageExecution()
{
	RelevantAttributesToCapture.Add(AttackPowerCapture());
	RelevantAttributesToCapture.Add(PhysicalNegationCapture());
	RelevantAttributesToCapture.Add(GuardedPhysicalNegationCapture());
	RelevantAttributesToCapture.Add(FireNegationCapture());
	RelevantAttributesToCapture.Add(GuardedFireNegationCapture());
}

void UBFDamageExecution::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams, FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();
	const FGameplayTagContainer* TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();
	const AActor* Target = ExecutionParams.GetTargetAbilitySystemComponent() ? ExecutionParams.GetTargetAbilitySystemComponent()->GetAvatarActor() : nullptr;
	if (TargetTags && BFDamageRules::IsDamageNegatedByState(*TargetTags))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFDamage negated target=%s frame=%llu"), *GetNameSafe(Target), GFrameCounter);
		return;
	}

	FAggregatorEvaluateParameters EvaluateParameters;
	EvaluateParameters.SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	EvaluateParameters.TargetTags = TargetTags;

	const EBFDamageType Type = BFDamageRules::GetDamageType(Spec.GetDynamicAssetTags());
	const bool bFire = Type == EBFDamageType::Fire;
	float AttackPower = 0.f;
	float Negation = 0.f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(AttackPowerCapture(), EvaluateParameters, AttackPower);
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(bFire ? FireNegationCapture() : PhysicalNegationCapture(), EvaluateParameters, Negation);
	const float AttackMultiplier = Spec.GetSetByCallerMagnitude(BFGameplayTags::SetByCaller_AttackMultiplier, true, 0.f);

	const bool bGuarded = Spec.GetDynamicAssetTags().HasTagExact(BFGameplayTags::Damage_Guarded);
	float GuardedNegation = 0.f;
	if (bGuarded)
	{
		ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(bFire ? GuardedFireNegationCapture() : GuardedPhysicalNegationCapture(), EvaluateParameters, GuardedNegation);
	}

	const float Damage = bGuarded ? BFDamageRules::CalculateGuardedDamage(AttackPower, AttackMultiplier, Negation, GuardedNegation)
		: BFDamageRules::CalculateDamage(AttackPower, AttackMultiplier, Negation);
	UE_LOG(LogBossFight, Log, TEXT("BFDamage target=%s type=%s attack_power=%.2f multiplier=%.3f negation=%.3f guarded=%d guard_negation=%.3f damage=%.2f frame=%llu"), *GetNameSafe(Target),
		bFire ? TEXT("fire") : TEXT("physical"), AttackPower, AttackMultiplier, Negation, bGuarded ? 1 : 0, GuardedNegation, Damage, GFrameCounter);
	if (Damage > 0.f)
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(UBFCombatAttributeSet::GetHPAttribute(), EGameplayModOp::AddBase, -Damage));
	}
}
