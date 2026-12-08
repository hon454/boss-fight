#include "AbilitySystem/BFDamageExecution.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "BossFight.h"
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
}

UBFDamageExecution::UBFDamageExecution()
{
	RelevantAttributesToCapture.Add(AttackPowerCapture());
	RelevantAttributesToCapture.Add(PhysicalNegationCapture());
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

	float AttackPower = 0.f;
	float PhysicalNegation = 0.f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(AttackPowerCapture(), EvaluateParameters, AttackPower);
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(PhysicalNegationCapture(), EvaluateParameters, PhysicalNegation);
	const float AttackMultiplier = Spec.GetSetByCallerMagnitude(BFGameplayTags::SetByCaller_AttackMultiplier, true, 0.f);

	const float Damage = BFDamageRules::CalculatePhysicalDamage(AttackPower, AttackMultiplier, PhysicalNegation);
	UE_LOG(LogBossFight, Log, TEXT("BFDamage target=%s attack_power=%.2f multiplier=%.3f negation=%.3f damage=%.2f frame=%llu"), *GetNameSafe(Target), AttackPower, AttackMultiplier, PhysicalNegation, Damage, GFrameCounter);
	if (Damage > 0.f)
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(UBFCombatAttributeSet::GetHPAttribute(), EGameplayModOp::AddBase, -Damage));
	}
}
