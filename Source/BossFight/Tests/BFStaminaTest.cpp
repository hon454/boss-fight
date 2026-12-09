#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFMeleeAttackAbility.h"
#include "AbilitySystem/BFSprintAbility.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "AbilitySystem/BFStaminaRules.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFCombatSettings.h"
#include "Combat/BFWeaponDefinition.h"
#include "GameplayEffect.h"
#include "Tests/BFTestStaminaCheat.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFStaminaDodgeRollCostTest, "BossFight.MovementAndCamera.Stamina.DodgeRollCost",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFStaminaRegenDelayTest, "BossFight.MovementAndCamera.Stamina.RegenDelay",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFStaminaClampRuleTest, "BossFight.MovementAndCamera.Stamina.ClampRule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFStaminaRegenHoldRuleTest, "BossFight.MovementAndCamera.Stamina.RegenHoldRule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFStaminaRegenHoldTest, "BossFight.MovementAndCamera.Stamina.RegenHold",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFStaminaAttackCostTest, "BossFight.Attack.Stamina.Cost",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFStaminaAttackInputDropTest, "BossFight.Attack.Stamina.InputDroppedAtZero",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFStaminaCostWaiveRuleTest, "BossFight.MovementAndCamera.Stamina.CostWaiveRule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFStaminaCostWaivedTest, "BossFight.MovementAndCamera.Stamina.CostWaived",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFStaminaTestData
{
	const TCHAR* PlayerCharacterClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* DodgeRollAbilityClassPath = TEXT("/Game/_BossFight/Player/Abilities/GA_Player_DodgeRoll.GA_Player_DodgeRoll_C");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float BeforeDelayMarginSeconds = 0.1f;
	constexpr float AfterDelayMarginSeconds = 0.3f;
	constexpr float MaxDodgeSeconds = 3.f;
	constexpr float HeldActionSeconds = 2.f;
	constexpr float PartialStamina = 50.f;

	struct FPlayerFixture
	{
		ABFPlayerCharacter* Player = nullptr;
		UBFAbilitySystemComponent* ASC = nullptr;
		FGameplayAbilitySpecHandle DodgeRoll;
		float DodgeRollCost = 0.f;
	};

	bool SpawnPlayer(FAutomationTestBase& Test, FBFTestWorld& World, FPlayerFixture& Out)
	{
		UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerCharacterClassPath);
		UClass* DodgeRollClass = LoadClass<UGameplayAbility>(nullptr, DodgeRollAbilityClassPath);
		if (!Test.TestNotNull(TEXT("Player blueprint loads"), PlayerClass) || !Test.TestNotNull(TEXT("Dodge Roll ability loads"), DodgeRollClass))
		{
			return false;
		}

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Out.Player = World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform::Identity, Params);
		if (!Test.TestNotNull(TEXT("Player blueprint spawns"), Out.Player))
		{
			return false;
		}
		Out.ASC = Out.Player->GetBFAbilitySystemComponent();

		const FGameplayAbilitySpec* Spec = Out.ASC->FindAbilitySpecFromClass(DodgeRollClass);
		if (!Test.TestNotNull(TEXT("Player is granted the Dodge Roll"), Spec))
		{
			return false;
		}
		Out.DodgeRoll = Spec->Handle;

		const UGameplayEffect* Cost = Spec->Ability->GetCostGameplayEffect();
		if (!Test.TestNotNull(TEXT("Dodge Roll has a cost effect"), Cost) || !Test.TestEqual(TEXT("Dodge Roll cost has one modifier"), Cost->Modifiers.Num(), 1))
		{
			return false;
		}
		const FGameplayModifierInfo& Modifier = Cost->Modifiers[0];
		float Magnitude = 0.f;
		Test.TestTrue(TEXT("Dodge Roll cost spends Stamina"), Modifier.Attribute == UBFPlayerAttributeSet::GetStaminaAttribute());
		Test.TestTrue(TEXT("Dodge Roll cost has a static value"), Modifier.ModifierMagnitude.GetStaticMagnitudeIfPossible(1.f, Magnitude));
		Out.DodgeRollCost = -Magnitude;
		return Test.TestTrue(TEXT("Dodge Roll cost is positive"), Out.DodgeRollCost > 0.f);
	}

	float GetStamina(const UAbilitySystemComponent* ASC)
	{
		return ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetStaminaAttribute());
	}

	void BeginNextFrameForTimerManager()
	{
		++GFrameCounter;
	}

	void Advance(UWorld* World, float Seconds)
	{
		const int32 Ticks = FMath::CeilToInt(Seconds / TickSeconds);
		for (int32 Index = 0; Index < Ticks; ++Index)
		{
			BeginNextFrameForTimerManager();
			World->Tick(LEVELTICK_All, TickSeconds);
		}
	}

	float AdvanceWhileTagged(UWorld* World, const UAbilitySystemComponent* ASC, const FGameplayTag& Tag, float MaxSeconds)
	{
		float Elapsed = 0.f;
		while (ASC->HasMatchingGameplayTag(Tag) && Elapsed < MaxSeconds)
		{
			BeginNextFrameForTimerManager();
			World->Tick(LEVELTICK_All, TickSeconds);
			Elapsed += TickSeconds;
		}
		return Elapsed;
	}

	float GetRegenDelaySeconds(FAutomationTestBase& Test, const ABFPlayerCharacter& Player)
	{
		float DelaySeconds = 0.f;
		if (Test.TestNotNull(TEXT("Player has a regen delay effect"), Player.StaminaRegenDelayEffect.Get()))
		{
			const UGameplayEffect* Delay = Player.StaminaRegenDelayEffect->GetDefaultObject<UGameplayEffect>();
			Test.TestTrue(TEXT("Regen delay has a static duration"), Delay->DurationMagnitude.GetStaticMagnitudeIfPossible(1.f, DelaySeconds));
		}
		return DelaySeconds;
	}

	void SetStamina(UAbilitySystemComponent* ASC, float Value)
	{
		ASC->SetNumericAttributeBase(UBFPlayerAttributeSet::GetStaminaAttribute(), Value);
	}

	const FGameplayAbilitySpec* FindAttackSpec(const UBFAbilitySystemComponent& ASC)
	{
		for (const FGameplayAbilitySpec& Spec : ASC.GetActivatableAbilities())
		{
			if (Spec.Ability && Spec.Ability->IsA<UBFMeleeAttackAbility>())
			{
				return &Spec;
			}
		}
		return nullptr;
	}

	const UBFAttackDefinition* FindFirstLightAttack(const ABFPlayerCharacter& Player)
	{
		return Player.WeaponDefinition ? Player.WeaponDefinition->FindFirstAttack(BFGameplayTags::InputTag_Attack_Light) : nullptr;
	}
}

bool FBFStaminaDodgeRollCostTest::RunTest(const FString& Parameters)
{
	using namespace BFStaminaTestData;

	const FBFScopedStaminaCostWaive CheatOff(0);
	FBFTestWorld World;
	FPlayerFixture Fixture;
	if (!SpawnPlayer(*this, World, Fixture))
	{
		return false;
	}

	Fixture.ASC->SetNumericAttributeBase(UBFPlayerAttributeSet::GetStaminaAttribute(), 0.f);
	TestFalse(TEXT("Dodge Roll does not activate at zero Stamina"), Fixture.ASC->TryActivateAbility(Fixture.DodgeRoll));
	TestEqual(TEXT("Stamina stays at zero"), GetStamina(Fixture.ASC), 0.f);

	const float BelowCost = Fixture.DodgeRollCost * 0.5f;
	Fixture.ASC->SetNumericAttributeBase(UBFPlayerAttributeSet::GetStaminaAttribute(), BelowCost);
	TestEqual(TEXT("Stamina is set below the cost"), GetStamina(Fixture.ASC), BelowCost);
	TestTrue(TEXT("Dodge Roll activates with Stamina below the cost"), Fixture.ASC->TryActivateAbility(Fixture.DodgeRoll));
	TestEqual(TEXT("Stamina drops to zero"), GetStamina(Fixture.ASC), 0.f);
	return true;
}

bool FBFStaminaRegenDelayTest::RunTest(const FString& Parameters)
{
	using namespace BFStaminaTestData;

	const FBFScopedStaminaCostWaive CheatOff(0);
	FBFTestWorld World;
	FPlayerFixture Fixture;
	if (!SpawnPlayer(*this, World, Fixture))
	{
		return false;
	}
	const float DelaySeconds = GetRegenDelaySeconds(*this, *Fixture.Player);
	if (!TestTrue(TEXT("Regen delay is longer than the test margin"), DelaySeconds > BeforeDelayMarginSeconds))
	{
		return false;
	}

	const float Full = GetStamina(Fixture.ASC);
	TestTrue(TEXT("Dodge Roll activates at full Stamina"), Fixture.ASC->TryActivateAbility(Fixture.DodgeRoll));
	const float Spent = GetStamina(Fixture.ASC);
	TestEqual(TEXT("Dodge Roll spends its cost"), Spent, Full - Fixture.DodgeRollCost);

	AdvanceWhileTagged(World.Get(), Fixture.ASC, BFGameplayTags::State_Dodge, MaxDodgeSeconds);
	TestFalse(TEXT("The Dodge Roll ends"), Fixture.ASC->HasMatchingGameplayTag(BFGameplayTags::State_Dodge));
	TestEqual(TEXT("Stamina does not regenerate during the Dodge Roll"), GetStamina(Fixture.ASC), Spent);

	Advance(World.Get(), DelaySeconds - BeforeDelayMarginSeconds);
	TestEqual(TEXT("Stamina does not regenerate before the delay after the Dodge Roll ends"), GetStamina(Fixture.ASC), Spent);

	Advance(World.Get(), BeforeDelayMarginSeconds + AfterDelayMarginSeconds);
	TestTrue(TEXT("Stamina regenerates after the delay"), GetStamina(Fixture.ASC) > Spent);
	return true;
}

bool FBFStaminaClampRuleTest::RunTest(const FString& Parameters)
{
	using BFStaminaRules::ClampStamina;

	TestEqual(TEXT("A cost from Stamina above 0 stops at 0"), ClampStamina(-10.f, 5.f, 105.f, 0.f), 0.f);
	TestEqual(TEXT("Regen below 0 rises from where Stamina is"), ClampStamina(-25.5f, -30.f, 105.f, 0.f), -25.5f);
	TestEqual(TEXT("Regen never passes the max"), ClampStamina(110.f, 104.f, 105.f, 0.f), 105.f);
	TestEqual(TEXT("A guard cost goes below 0 down to the floor"), ClampStamina(-30.f, 105.f, 105.f, -105.f), -30.f);
	TestEqual(TEXT("A guard cost stops at the floor"), ClampStamina(-200.f, 105.f, 105.f, -105.f), -105.f);
	TestEqual(TEXT("A cost below 0 without the guard floor goes no lower"), ClampStamina(-40.f, -30.f, 105.f, 0.f), -30.f);
	return true;
}

bool FBFStaminaRegenHoldRuleTest::RunTest(const FString& Parameters)
{
	using BFStaminaRules::GetRegenHoldChange;
	using BFStaminaRules::IsRegenHeld;

	FGameplayTagContainer HoldTags;
	HoldTags.AddTag(BFGameplayTags::State_Attack);
	HoldTags.AddTag(BFGameplayTags::State_Dodge);

	FGameplayTagContainer None;
	FGameplayTagContainer Attacking(BFGameplayTags::State_Attack);
	FGameplayTagContainer Dodging(BFGameplayTags::State_Dodge);
	FGameplayTagContainer Sprinting(BFGameplayTags::State_Sprint);
	FGameplayTagContainer AttackCancelWindow(BFGameplayTags::State_Attack);
	AttackCancelWindow.AddTag(BFGameplayTags::State_CancelWindow_Attack);

	TestFalse(TEXT("No action does not hold regen"), IsRegenHeld(None, HoldTags));
	TestTrue(TEXT("An attack holds regen"), IsRegenHeld(Attacking, HoldTags));
	TestTrue(TEXT("A Dodge Roll or Backstep holds regen"), IsRegenHeld(Dodging, HoldTags));
	TestTrue(TEXT("An attack in its Cancel Window still holds regen"), IsRegenHeld(AttackCancelWindow, HoldTags));
	TestFalse(TEXT("Sprint does not hold regen"), IsRegenHeld(Sprinting, HoldTags));
	TestFalse(TEXT("Empty hold tags hold nothing"), IsRegenHeld(Attacking, FGameplayTagContainer()));

	TestTrue(TEXT("Starting an action begins the hold"), GetRegenHoldChange(false, Attacking, HoldTags) == EBFStaminaRegenHoldChange::Begin);
	TestTrue(TEXT("Ending the last action ends the hold"), GetRegenHoldChange(true, None, HoldTags) == EBFStaminaRegenHoldChange::End);
	TestTrue(TEXT("Going from attack to Dodge Roll keeps the hold"), GetRegenHoldChange(true, Dodging, HoldTags) == EBFStaminaRegenHoldChange::None);
	TestTrue(TEXT("No action and no hold changes nothing"), GetRegenHoldChange(false, None, HoldTags) == EBFStaminaRegenHoldChange::None);
	return true;
}

bool FBFStaminaRegenHoldTest::RunTest(const FString& Parameters)
{
	using namespace BFStaminaTestData;

	const FBFScopedStaminaCostWaive CheatOff(0);
	FBFTestWorld World;
	FPlayerFixture Fixture;
	if (!SpawnPlayer(*this, World, Fixture))
	{
		return false;
	}
	const float DelaySeconds = GetRegenDelaySeconds(*this, *Fixture.Player);
	if (!TestTrue(TEXT("Regen delay is longer than the test margin"), DelaySeconds > BeforeDelayMarginSeconds))
	{
		return false;
	}

	SetStamina(Fixture.ASC, PartialStamina);
	Fixture.ASC->AddLooseGameplayTag(BFGameplayTags::State_Attack);
	Advance(World.Get(), DelaySeconds + HeldActionSeconds);
	TestEqual(TEXT("Stamina does not regenerate while an attack is in progress"), GetStamina(Fixture.ASC), PartialStamina);

	Fixture.ASC->AddLooseGameplayTag(BFGameplayTags::State_Dodge);
	Fixture.ASC->RemoveLooseGameplayTag(BFGameplayTags::State_Attack);
	Advance(World.Get(), DelaySeconds + HeldActionSeconds);
	TestEqual(TEXT("Stamina does not regenerate when the attack turns into a Dodge Roll"), GetStamina(Fixture.ASC), PartialStamina);

	Fixture.ASC->RemoveLooseGameplayTag(BFGameplayTags::State_Dodge);
	Advance(World.Get(), DelaySeconds - BeforeDelayMarginSeconds);
	TestEqual(TEXT("Stamina does not regenerate before the delay after the action ends"), GetStamina(Fixture.ASC), PartialStamina);

	Advance(World.Get(), BeforeDelayMarginSeconds + AfterDelayMarginSeconds);
	TestTrue(TEXT("Stamina regenerates after the delay"), GetStamina(Fixture.ASC) > PartialStamina);
	return true;
}

bool FBFStaminaAttackCostTest::RunTest(const FString& Parameters)
{
	using namespace BFStaminaTestData;

	const FBFScopedStaminaCostWaive CheatOff(0);
	FBFTestWorld World;
	FPlayerFixture Fixture;
	if (!SpawnPlayer(*this, World, Fixture))
	{
		return false;
	}
	const FGameplayAbilitySpec* AttackSpec = FindAttackSpec(*Fixture.ASC);
	const UBFAttackDefinition* FirstAttack = FindFirstLightAttack(*Fixture.Player);
	if (!TestNotNull(TEXT("Player is granted the Light Attack"), AttackSpec) || !TestNotNull(TEXT("The weapon has a first Light Attack"), FirstAttack))
	{
		return false;
	}
	const FGameplayAbilitySpecHandle Attack = AttackSpec->Handle;
	TestTrue(TEXT("The first Light Attack costs Stamina"), FirstAttack->StaminaCost > 0.f);
	TestNull(TEXT("The Light Attack spends Stamina per attack, not through the ability cost"), AttackSpec->Ability->GetCostGameplayEffect());

	SetStamina(Fixture.ASC, 0.f);
	TestFalse(TEXT("The Light Attack does not activate at zero Stamina"), Fixture.ASC->TryActivateAbility(Attack));
	TestEqual(TEXT("Stamina stays at zero"), GetStamina(Fixture.ASC), 0.f);

	const float Full = Fixture.ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetMaxStaminaAttribute());
	SetStamina(Fixture.ASC, Full);
	TestTrue(TEXT("The Light Attack activates at full Stamina"), Fixture.ASC->TryActivateAbility(Attack));
	TestEqual(TEXT("The first attack spends its definition's Stamina cost once"), GetStamina(Fixture.ASC), Full - FirstAttack->StaminaCost);
	Fixture.ASC->CancelAbilityHandle(Attack);

	const float BelowCost = FirstAttack->StaminaCost * 0.5f;
	SetStamina(Fixture.ASC, BelowCost);
	TestTrue(TEXT("The Light Attack activates with Stamina below its cost"), Fixture.ASC->TryActivateAbility(Attack));
	TestEqual(TEXT("Stamina stops at zero"), GetStamina(Fixture.ASC), 0.f);
	Fixture.ASC->CancelAbilityHandle(Attack);
	return true;
}

bool FBFStaminaAttackInputDropTest::RunTest(const FString& Parameters)
{
	using namespace BFStaminaTestData;

	const FBFScopedStaminaCostWaive CheatOff(0);
	FBFTestWorld World;
	FPlayerFixture Fixture;
	if (!SpawnPlayer(*this, World, Fixture))
	{
		return false;
	}
	const FGameplayAbilitySpec* AttackSpec = FindAttackSpec(*Fixture.ASC);
	if (!TestNotNull(TEXT("Player is granted the Light Attack"), AttackSpec))
	{
		return false;
	}
	const FGameplayAbilitySpecHandle Attack = AttackSpec->Handle;
	auto IsAttackActive = [&Fixture, Attack]()
	{
		const FGameplayAbilitySpec* Spec = Fixture.ASC->FindAbilitySpecFromHandle(Attack);
		return Spec && Spec->IsActive();
	};

	SetStamina(Fixture.ASC, 0.f);
	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
	TestFalse(TEXT("A Light Attack input at zero Stamina does not activate"), IsAttackActive());
	TestFalse(TEXT("A Light Attack input at zero Stamina is not buffered"), Fixture.ASC->GetBufferedInput().IsSet());

	Fixture.ASC->AddLooseGameplayTag(BFGameplayTags::State_Attack);
	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
	TestFalse(TEXT("A blocked Light Attack input at zero Stamina is not buffered"), Fixture.ASC->GetBufferedInput().IsSet());

	SetStamina(Fixture.ASC, 1.f);
	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
	TestTrue(TEXT("A blocked Light Attack input with Stamina above zero is buffered"), Fixture.ASC->GetBufferedInput().IsSet());

	SetStamina(Fixture.ASC, 0.f);
	Fixture.ASC->RemoveLooseGameplayTag(BFGameplayTags::State_Attack);
	Fixture.ASC->FlushInputBuffer();
	TestFalse(TEXT("A buffered Light Attack input is dropped when Stamina reaches zero"), Fixture.ASC->GetBufferedInput().IsSet());
	TestFalse(TEXT("The dropped input does not activate the Light Attack"), IsAttackActive());
	return true;
}

bool FBFStaminaCostWaiveRuleTest::RunTest(const FString& Parameters)
{
	using BFStaminaRules::IsCostWaived;

	TestTrue(TEXT("Without an override the asset default waives the cost"), IsCostWaived(-1, true));
	TestFalse(TEXT("Without an override the asset default spends Stamina"), IsCostWaived(-1, false));
	TestFalse(TEXT("Override 0 spends Stamina over a waiving default"), IsCostWaived(0, true));
	TestTrue(TEXT("Override 1 waives the cost over a spending default"), IsCostWaived(1, false));
	return true;
}

bool FBFStaminaCostWaivedTest::RunTest(const FString& Parameters)
{
	using namespace BFStaminaTestData;

	const FBFScopedStaminaCostWaive FollowAsset(-1);
	if (!TestTrue(TEXT("The Stamina cheat console variable exists"), FollowAsset.IsFound()))
	{
		return false;
	}
	FBFTestWorld World;
	FPlayerFixture Fixture;
	if (!SpawnPlayer(*this, World, Fixture))
	{
		return false;
	}
	const UBFCombatSettings* Settings = Fixture.Player->CombatSettings;
	if (!TestNotNull(TEXT("Player has combat settings"), Settings) || !TestTrue(TEXT("DA_Combat waives the Stamina cost by default"), Settings->bWaiveStaminaCost))
	{
		return false;
	}
	TestTrue(TEXT("The cheat follows DA_Combat"), Fixture.ASC->IsStaminaCostWaived());

	const float Full = GetStamina(Fixture.ASC);
	TestTrue(TEXT("Dodge Roll activates"), Fixture.ASC->TryActivateAbility(Fixture.DodgeRoll));
	TestEqual(TEXT("Dodge Roll spends no Stamina with the cheat on"), GetStamina(Fixture.ASC), Full);
	AdvanceWhileTagged(World.Get(), Fixture.ASC, BFGameplayTags::State_Dodge, MaxDodgeSeconds);

	const FGameplayAbilitySpec* AttackSpec = FindAttackSpec(*Fixture.ASC);
	if (TestNotNull(TEXT("Player is granted the Light Attack"), AttackSpec))
	{
		const FGameplayAbilitySpecHandle Attack = AttackSpec->Handle;
		TestTrue(TEXT("The Light Attack activates"), Fixture.ASC->TryActivateAbility(Attack));
		TestEqual(TEXT("The Light Attack spends no Stamina with the cheat on"), GetStamina(Fixture.ASC), Full);
		Fixture.ASC->CancelAbilityHandle(Attack);
	}

	const FGameplayAbilitySpec* SprintSpec = nullptr;
	for (const FGameplayAbilitySpec& Spec : Fixture.ASC->GetActivatableAbilities())
	{
		if (Spec.Ability && Spec.Ability->IsA<UBFSprintAbility>())
		{
			SprintSpec = &Spec;
		}
	}
	if (TestNotNull(TEXT("Player is granted the Sprint"), SprintSpec))
	{
		const FGameplayAbilitySpecHandle Sprint = SprintSpec->Handle;
		TestTrue(TEXT("Sprint activates"), Fixture.ASC->TryActivateAbility(Sprint));
		Advance(World.Get(), HeldActionSeconds);
		TestEqual(TEXT("Sprint drains no Stamina with the cheat on"), GetStamina(Fixture.ASC), Full);
		Fixture.ASC->CancelAbilityHandle(Sprint);
	}

	SetStamina(Fixture.ASC, 0.f);
	TestTrue(TEXT("Dodge Roll activates at zero Stamina with the cheat on"), Fixture.ASC->TryActivateAbility(Fixture.DodgeRoll));
	AdvanceWhileTagged(World.Get(), Fixture.ASC, BFGameplayTags::State_Dodge, MaxDodgeSeconds);

	{
		const FBFScopedStaminaCostWaive CheatOff(0);
		TestFalse(TEXT("The console variable turns the cheat off while running"), Fixture.ASC->IsStaminaCostWaived());
		SetStamina(Fixture.ASC, Full);
		TestTrue(TEXT("Dodge Roll activates with the cheat off"), Fixture.ASC->TryActivateAbility(Fixture.DodgeRoll));
		TestEqual(TEXT("Dodge Roll spends its cost with the cheat off"), GetStamina(Fixture.ASC), Full - Fixture.DodgeRollCost);
	}
	TestTrue(TEXT("Restoring the console variable follows DA_Combat again"), Fixture.ASC->IsStaminaCostWaived());
	return true;
}

#endif
