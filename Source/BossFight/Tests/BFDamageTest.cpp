#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFDamageExecution.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Character/BFTrainingDummy.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageRules.h"
#include "GameplayEffect.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPhysicalDamageFormulaTest, "BossFight.Attack.Damage.Formula",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDamageNegatedByStateTest, "BossFight.Attack.Damage.IFramesRule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDamageExecutionTest, "BossFight.Attack.Damage.Execution",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFireDamageFormulaTest, "BossFight.Attack.Damage.FireFormula",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFireDamageExecutionTest, "BossFight.Attack.Damage.FireExecution",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDamageTestData
{
	constexpr float AttackPower = 100.f;
	constexpr float MaxHP = 500.f;
	constexpr float PhysicalNegation = 0.1f;
	constexpr float AttackMultiplier = 1.2f;
	constexpr float Tolerance = 0.01f;

	void ApplyDamage(UAbilitySystemComponent& Source, UAbilitySystemComponent& Target, const UGameplayEffect& Effect, const FGameplayTagContainer& DynamicTags = FGameplayTagContainer())
	{
		FGameplayEffectSpec Spec(&Effect, Source.MakeEffectContext(), 1.f);
		Spec.SetSetByCallerMagnitude(BFGameplayTags::SetByCaller_AttackMultiplier, AttackMultiplier);
		Spec.AppendDynamicAssetTags(DynamicTags);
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

bool FBFFireDamageFormulaTest::RunTest(const FString& Parameters)
{
	using namespace BFDamageRules;

	TestEqual(TEXT("Physical damage picks the physical negation"), SelectNegation(EBFDamageType::Physical, 0.1f, 0.3f), 0.1f);
	TestEqual(TEXT("Fire damage picks the fire negation"), SelectNegation(EBFDamageType::Fire, 0.1f, 0.3f), 0.3f);
	TestEqual(TEXT("Fire damage uses the same formula with the fire negation"), CalculateDamage(100.f, 1.2f, 0.3f), 84.f, 1.e-3f);
	TestEqual(TEXT("A guarded fire hit takes the fire guard negation off"), CalculateGuardedDamage(100.f, 1.2f, 0.3f, 0.25f), 63.f, 1.e-3f);
	TestEqual(TEXT("The physical formulas are unchanged"), CalculateGuardedPhysicalDamage(100.f, 1.2f, 0.2f, 0.5f), CalculateGuardedDamage(100.f, 1.2f, 0.2f, 0.5f));

	FGameplayTagContainer FireTags;
	FireTags.AddTag(BFGameplayTags::Damage_Fire);
	TestEqual(TEXT("The fire tag marks fire damage"), GetDamageType(FireTags), EBFDamageType::Fire);
	TestEqual(TEXT("No tag is physical damage"), GetDamageType(FGameplayTagContainer()), EBFDamageType::Physical);
	return true;
}

bool FBFFireDamageExecutionTest::RunTest(const FString& Parameters)
{
	using namespace BFDamageTestData;
	constexpr float FireNegation = 0.3f;
	constexpr float GuardedPhysicalNegation = 0.8f;
	constexpr float GuardedFireNegation = 0.4f;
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
	TargetASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetDamageNegationFireAttribute(), FireNegation);
	TargetASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetGuardedDamageNegationPhysicalAttribute(), GuardedPhysicalNegation);
	TargetASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetGuardedDamageNegationFireAttribute(), GuardedFireNegation);

	UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage(), TEXT("GE_TestFireDamage"));
	Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
	FGameplayEffectExecutionDefinition Execution;
	Execution.CalculationClass = UBFDamageExecution::StaticClass();
	Effect->Executions.Add(Execution);

	FGameplayTagContainer Fire;
	Fire.AddTag(BFGameplayTags::Damage_Fire);
	float HP = MaxHP;
	ApplyDamage(*SourceASC, *TargetASC, *Effect, Fire);
	HP -= BFDamageRules::CalculateDamage(AttackPower, AttackMultiplier, FireNegation);
	TestEqual(TEXT("A fire hit uses DamageNegationFire"), TargetASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), HP, Tolerance);

	FGameplayTagContainer GuardedFire = Fire;
	GuardedFire.AddTag(BFGameplayTags::Damage_Guarded);
	ApplyDamage(*SourceASC, *TargetASC, *Effect, GuardedFire);
	HP -= BFDamageRules::CalculateGuardedDamage(AttackPower, AttackMultiplier, FireNegation, GuardedFireNegation);
	TestEqual(TEXT("A guarded fire hit uses the shield's fire guard negation"), TargetASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), HP, Tolerance);

	TargetASC->AddLooseGameplayTag(BFGameplayTags::State_IFrames);
	ApplyDamage(*SourceASC, *TargetASC, *Effect, Fire);
	TestEqual(TEXT("A fire hit during I-Frames deals no damage"), TargetASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), HP, Tolerance);
	TargetASC->RemoveLooseGameplayTag(BFGameplayTags::State_IFrames);
	return true;
}

#endif
