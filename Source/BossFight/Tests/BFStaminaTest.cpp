#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Character/BFPlayerCharacter.h"
#include "GameplayEffect.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFStaminaDodgeRollCostTest, "BossFight.MovementAndCamera.Stamina.DodgeRollCost",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFStaminaRegenDelayTest, "BossFight.MovementAndCamera.Stamina.RegenDelay",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFStaminaTestData
{
	const TCHAR* PlayerCharacterClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* DodgeRollAbilityClassPath = TEXT("/Game/_BossFight/Player/Abilities/GA_Player_DodgeRoll.GA_Player_DodgeRoll_C");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float BeforeDelayMarginSeconds = 0.1f;
	constexpr float AfterDelayMarginSeconds = 0.3f;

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
}

bool FBFStaminaDodgeRollCostTest::RunTest(const FString& Parameters)
{
	using namespace BFStaminaTestData;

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

	FBFTestWorld World;
	FPlayerFixture Fixture;
	if (!SpawnPlayer(*this, World, Fixture))
	{
		return false;
	}

	if (!TestNotNull(TEXT("Player has a regen delay effect"), Fixture.Player->StaminaRegenDelayEffect.Get()))
	{
		return false;
	}
	float DelaySeconds = 0.f;
	const UGameplayEffect* Delay = Fixture.Player->StaminaRegenDelayEffect->GetDefaultObject<UGameplayEffect>();
	TestTrue(TEXT("Regen delay has a static duration"), Delay->DurationMagnitude.GetStaticMagnitudeIfPossible(1.f, DelaySeconds));
	if (!TestTrue(TEXT("Regen delay is longer than the test margin"), DelaySeconds > BeforeDelayMarginSeconds))
	{
		return false;
	}

	const float Full = GetStamina(Fixture.ASC);
	TestTrue(TEXT("Dodge Roll activates at full Stamina"), Fixture.ASC->TryActivateAbility(Fixture.DodgeRoll));
	const float Spent = GetStamina(Fixture.ASC);
	TestEqual(TEXT("Dodge Roll spends its cost"), Spent, Full - Fixture.DodgeRollCost);

	Advance(World.Get(), DelaySeconds - BeforeDelayMarginSeconds);
	TestEqual(TEXT("Stamina does not regenerate before the delay"), GetStamina(Fixture.ASC), Spent);

	Advance(World.Get(), BeforeDelayMarginSeconds + AfterDelayMarginSeconds);
	TestTrue(TEXT("Stamina regenerates after the delay"), GetStamina(Fixture.ASC) > Spent);
	return true;
}

#endif
