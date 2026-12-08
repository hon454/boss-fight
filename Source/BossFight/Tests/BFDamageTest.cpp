#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFDamageExecution.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Character/BFTrainingDummy.h"
#include "Combat/BFDamageRules.h"
#include "GameplayEffect.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicalDamageFormulaTest, "BossFight.Attack.Damage.Formula",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDamageNegatedByStateTest, "BossFight.Attack.Damage.IFramesRule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDamageExecutionTest, "BossFight.Attack.Damage.Execution",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDamageTestData
{
	constexpr float AttackPower = 100.f;
	constexpr float MaxHP = 500.f;
	constexpr float PhysicalNegation = 0.1f;
	constexpr float AttackMultiplier = 1.2f;
	constexpr float Tolerance = 0.01f;

	void ApplyDamage(UAbilitySystemComponent& Source, UAbilitySystemComponent& Target, const UGameplayEffect& Effect)
	{
		FGameplayEffectSpec Spec(&Effect, Source.MakeEffectContext(), 1.f);
		Spec.SetSetByCallerMagnitude(BFGameplayTags::SetByCaller_AttackMultiplier, AttackMultiplier);
		Source.ApplyGameplayEffectSpecToTarget(Spec, &Target);
	}
}

bool FBFPhysicalDamageFormulaTest::RunTest(const FString& Parameters)
{
	using BFDamageRules::CalculatePhysicalDamage;

	TestEqual(TEXT("Light 1 against no negation"), CalculatePhysicalDamage(100.f, 1.f, 0.f), 100.f);
	TestEqual(TEXT("Light 2 against no negation"), CalculatePhysicalDamage(100.f, 1.05f, 0.f), 105.f);
	TestEqual(TEXT("Light 3 against no negation"), CalculatePhysicalDamage(100.f, 1.2f, 0.f), 120.f);
	TestEqual(TEXT("Negation reduces damage"), CalculatePhysicalDamage(100.f, 1.2f, 0.2f), 96.f);
	TestEqual(TEXT("Full negation leaves no damage"), CalculatePhysicalDamage(100.f, 1.2f, 1.f), 0.f);
	TestEqual(TEXT("Negation above one never heals"), CalculatePhysicalDamage(100.f, 1.f, 1.5f), 0.f);
	return true;
}

bool FBFDamageNegatedByStateTest::RunTest(const FString& Parameters)
{
	FGameplayTagContainer Tags;
	TestFalse(TEXT("No state tags take damage"), BFDamageRules::IsDamageNegatedByState(Tags));
	Tags.AddTag(BFGameplayTags::State_Attack);
	TestFalse(TEXT("Attacking still takes damage"), BFDamageRules::IsDamageNegatedByState(Tags));
	Tags.AddTag(BFGameplayTags::State_IFrames);
	TestTrue(TEXT("I-Frames negate damage"), BFDamageRules::IsDamageNegatedByState(Tags));
	return true;
}

bool FBFDamageExecutionTest::RunTest(const FString& Parameters)
{
	using namespace BFDamageTestData;
	FBFTestWorld World;
	ABFTrainingDummy* Attacker = World.Spawn<ABFTrainingDummy>();
	ABFTrainingDummy* Target = World.Spawn<ABFTrainingDummy>();
	if (!TestNotNull(TEXT("Attacker spawns"), Attacker) || !TestNotNull(TEXT("Target spawns"), Target))
	{
		return false;
	}
	UBFAbilitySystemComponent* SourceASC = Attacker->GetBFAbilitySystemComponent();
	UBFAbilitySystemComponent* TargetASC = Target->GetBFAbilitySystemComponent();
	SourceASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetAttackPowerAttribute(), AttackPower);
	TargetASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), MaxHP);
	TargetASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), MaxHP);
	TargetASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetDamageNegationPhysicalAttribute(), PhysicalNegation);

	UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage(), TEXT("GE_TestDamage"));
	Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
	FGameplayEffectExecutionDefinition Execution;
	Execution.CalculationClass = UBFDamageExecution::StaticClass();
	Effect->Executions.Add(Execution);

	const float Expected = MaxHP - BFDamageRules::CalculatePhysicalDamage(AttackPower, AttackMultiplier, PhysicalNegation);
	ApplyDamage(*SourceASC, *TargetASC, *Effect);
	TestEqual(TEXT("The execution takes AttackPower x multiplier x (1 - negation) from HP"), TargetASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), Expected, Tolerance);
	TestEqual(TEXT("The attacker's HP is untouched"), SourceASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), SourceASC->GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()), Tolerance);

	TargetASC->AddLooseGameplayTag(BFGameplayTags::State_IFrames);
	ApplyDamage(*SourceASC, *TargetASC, *Effect);
	TestEqual(TEXT("A target with I-Frames takes no damage"), TargetASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), Expected, Tolerance);
	TargetASC->RemoveLooseGameplayTag(BFGameplayTags::State_IFrames);

	for (int32 Hit = 0; Hit < 10; ++Hit)
	{
		ApplyDamage(*SourceASC, *TargetASC, *Effect);
	}
	TestEqual(TEXT("HP never goes below zero"), TargetASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), 0.f, Tolerance);
	return true;
}

#endif
