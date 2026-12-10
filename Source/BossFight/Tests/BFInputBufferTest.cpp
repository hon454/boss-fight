#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFAnimNotifyState_GrantTag.h"
#include "AbilitySystem/BFDodgeAbility.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFMeleeAttackAbility.h"
#include "Animation/AnimMontage.h"
#include "Character/BFPlayerCharacter.h"
#include "Tests/BFTestBufferedAbility.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferHoldTest, "BossFight.InputBuffer.AbilityPath.HoldUntilUnblocked",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferValidTimeTest, "BossFight.InputBuffer.AbilityPath.ValidTime",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferLastInputTest, "BossFight.InputBuffer.AbilityPath.LastInputWins",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferCancelWindowTest, "BossFight.InputBuffer.AbilityPath.CancelWindow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferPassthroughTest, "BossFight.InputBuffer.AbilityPath.Passthrough",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferReleaseTest, "BossFight.InputBuffer.AbilityPath.ReleaseWhileHeld",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferCostTest, "BossFight.InputBuffer.AbilityPath.UnpayableCost",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferDodgePolicyTest, "BossFight.InputBuffer.DodgePolicy",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferDodgeInputWindowPathTest, "BossFight.InputBuffer.AbilityPath.DodgeInputWindow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferChainStartWindowTest, "BossFight.InputBuffer.AbilityPath.ChainStartWindow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFInputBufferTestData
{
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float ValidSeconds = 0.35f;

	struct FFixture
	{
		FBFTestWorld World;
		ABFPlayerCharacter* Player = nullptr;
		UBFAbilitySystemComponent* ASC = nullptr;

		bool Spawn(FAutomationTestBase& Test)
		{
			Player = World.SpawnWithBlueprintMesh<ABFPlayerCharacter>();
			if (!Test.TestNotNull(TEXT("Player spawned"), Player))
			{
				return false;
			}
			ASC = Player->GetBFAbilitySystemComponent();
			ASC->SetInputBufferSeconds(ValidSeconds);
			return true;
		}

		template <typename AbilityType>
		AbilityType* Grant(const FGameplayTag& InputTag)
		{
			FBFAbilityGrant Grant;
			Grant.Ability = AbilityType::StaticClass();
			Grant.InputTag = InputTag;
			const FGameplayAbilitySpecHandle Handle = ASC->GrantAbility(Grant);
			const FGameplayAbilitySpec* Spec = ASC->FindAbilitySpecFromHandle(Handle);
			return Spec ? Cast<AbilityType>(Spec->GetPrimaryInstance()) : nullptr;
		}

		void Advance(float Seconds)
		{
			const int32 Ticks = FMath::Max(1, FMath::CeilToInt(Seconds / TickSeconds - KINDA_SMALL_NUMBER));
			for (int32 Index = 0; Index < Ticks; ++Index)
			{
				++GFrameCounter;
				World.Get()->Tick(LEVELTICK_All, TickSeconds);
			}
		}

		void Block() { ASC->AddLooseGameplayTag(BFGameplayTags::State_Attack); }
		void Unblock() { ASC->RemoveLooseGameplayTag(BFGameplayTags::State_Attack); }
		void OpenCancelWindow() { ASC->AddLooseGameplayTag(BFGameplayTags::State_CancelWindow_Attack); }
		void OpenDodgeInputWindow() { ASC->AddLooseGameplayTag(BFGameplayTags::State_InputWindow_Dodge); }
		void CloseDodgeInputWindow() { ASC->RemoveLooseGameplayTag(BFGameplayTags::State_InputWindow_Dodge); }
		void OpenDodgeCancelWindow() { ASC->AddLooseGameplayTag(BFGameplayTags::State_CancelWindow_Dodge); }
	};
}

bool FBFInputBufferHoldTest::RunTest(const FString& Parameters)
{
	using namespace BFInputBufferTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	UBFTestBufferedAbility* Attack = Fixture.Grant<UBFTestBufferedAbility>(BFGameplayTags::InputTag_Attack_Light);
	if (!TestNotNull(TEXT("Buffered ability has an instance"), Attack))
	{
		return false;
	}

	Fixture.Block();
	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
	TestEqual(TEXT("A blocked input does not activate"), Attack->ActivationCount, 0);
	TestTrue(TEXT("A blocked input is stored"), Fixture.ASC->GetBufferedInput().IsSet());

	Fixture.Advance(0.1f);
	TestEqual(TEXT("A stored input waits while the state blocks it"), Attack->ActivationCount, 0);

	Fixture.Unblock();
	TestEqual(TEXT("A stored input does not run before the frame flush"), Attack->ActivationCount, 0);
	Fixture.Advance(TickSeconds);
	TestEqual(TEXT("A stored input runs in the frame the block ends"), Attack->ActivationCount, 1);
	TestFalse(TEXT("A run input leaves the buffer"), Fixture.ASC->GetBufferedInput().IsSet());

	Fixture.Advance(0.1f);
	TestEqual(TEXT("A run input runs once"), Attack->ActivationCount, 1);
	return true;
}

bool FBFInputBufferValidTimeTest::RunTest(const FString& Parameters)
{
	using namespace BFInputBufferTestData;

	struct FCase
	{
		const TCHAR* What;
		float PressedBeforeWindow;
		int32 ExpectedActivations;
	};
	const FCase Cases[] = {
		{ TEXT("Pressed valid - 0.05 s before the cancel window runs"), ValidSeconds - 0.05f, 1 },
		{ TEXT("Pressed valid + 0.1 s before the cancel window does not run"), ValidSeconds + 0.1f, 0 },
	};

	for (const FCase& Case : Cases)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		UBFTestBufferedAbility* Attack = Fixture.Grant<UBFTestBufferedAbility>(BFGameplayTags::InputTag_Attack_Light);
		if (!TestNotNull(TEXT("Buffered ability has an instance"), Attack))
		{
			return false;
		}

		Fixture.Block();
		Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
		Fixture.Advance(Case.PressedBeforeWindow - TickSeconds);
		Fixture.OpenCancelWindow();
		Fixture.Advance(TickSeconds);
		TestEqual(Case.What, Attack->ActivationCount, Case.ExpectedActivations);
		TestFalse(TEXT("The buffer is empty afterwards"), Fixture.ASC->GetBufferedInput().IsSet());
	}
	return true;
}

bool FBFInputBufferLastInputTest::RunTest(const FString& Parameters)
{
	using namespace BFInputBufferTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	UBFTestBufferedAbility* Attack = Fixture.Grant<UBFTestBufferedAbility>(BFGameplayTags::InputTag_Attack_Light);
	UBFTestBufferedAbility* Roll = Fixture.Grant<UBFTestBufferedAbility>(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	if (!TestNotNull(TEXT("Attack has an instance"), Attack) || !TestNotNull(TEXT("Roll has an instance"), Roll))
	{
		return false;
	}

	Fixture.Block();
	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
	Fixture.Advance(TickSeconds);
	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	Fixture.Advance(TickSeconds);
	Fixture.OpenCancelWindow();
	Fixture.Advance(TickSeconds);

	TestEqual(TEXT("The replaced input does not run"), Attack->ActivationCount, 0);
	TestEqual(TEXT("The last input runs"), Roll->ActivationCount, 1);
	return true;
}

bool FBFInputBufferCancelWindowTest::RunTest(const FString& Parameters)
{
	using namespace BFInputBufferTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	UBFTestBufferedAbility* Attack = Fixture.Grant<UBFTestBufferedAbility>(BFGameplayTags::InputTag_Attack_Light);
	if (!TestNotNull(TEXT("Buffered ability has an instance"), Attack))
	{
		return false;
	}

	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
	TestEqual(TEXT("An unblocked input runs in the press call"), Attack->ActivationCount, 1);
	TestFalse(TEXT("An unblocked input is not stored"), Fixture.ASC->GetBufferedInput().IsSet());

	Fixture.Block();
	Fixture.OpenCancelWindow();
	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
	TestEqual(TEXT("Inside the cancel window the press reaches the ability in the press call"), Attack->InputPressedCount, 1);
	TestFalse(TEXT("Inside the cancel window the input is not stored"), Fixture.ASC->GetBufferedInput().IsSet());
	return true;
}

bool FBFInputBufferPassthroughTest::RunTest(const FString& Parameters)
{
	using namespace BFInputBufferTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	UBFTestInputAbility* Sprint = Fixture.Grant<UBFTestInputAbility>(BFGameplayTags::InputTag_Dodge_Sprint);
	if (!TestNotNull(TEXT("Passthrough ability has an instance"), Sprint))
	{
		return false;
	}

	Fixture.Block();
	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Dodge_Sprint);
	TestEqual(TEXT("An ability without blocking tags runs at once"), Sprint->ActivationCount, 1);
	TestFalse(TEXT("A held input is never stored"), Fixture.ASC->GetBufferedInput().IsSet());
	Fixture.ASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Dodge_Sprint);
	TestEqual(TEXT("Its release reaches the ability at once"), Sprint->InputReleasedCount, 1);
	return true;
}

bool FBFInputBufferReleaseTest::RunTest(const FString& Parameters)
{
	using namespace BFInputBufferTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	UBFTestBufferedAbility* Roll = Fixture.Grant<UBFTestBufferedAbility>(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	if (!TestNotNull(TEXT("Buffered ability has an instance"), Roll))
	{
		return false;
	}

	Fixture.Block();
	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	Fixture.ASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	TestEqual(TEXT("A release of a stored input is held with it"), Roll->InputReleasedCount, 0);
	TestTrue(TEXT("The stored input is still there"), Fixture.ASC->GetBufferedInput().IsSet());

	Fixture.Unblock();
	Fixture.Advance(TickSeconds);
	TestEqual(TEXT("The stored input runs"), Roll->ActivationCount, 1);
	TestEqual(TEXT("Its held release follows the press"), Roll->InputReleasedCount, 1);
	return true;
}

bool FBFInputBufferCostTest::RunTest(const FString& Parameters)
{
	using namespace BFInputBufferTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	UBFTestBufferedAbility* Attack = Fixture.Grant<UBFTestBufferedAbility>(BFGameplayTags::InputTag_Attack_Light);
	if (!TestNotNull(TEXT("Buffered ability has an instance"), Attack))
	{
		return false;
	}

	Fixture.Block();
	Attack->bCanPayCost = false;
	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
	TestFalse(TEXT("An input whose cost cannot be paid is not stored"), Fixture.ASC->GetBufferedInput().IsSet());

	Attack->bCanPayCost = true;
	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
	TestTrue(TEXT("A payable input is stored"), Fixture.ASC->GetBufferedInput().IsSet());
	Attack->bCanPayCost = false;
	Fixture.Advance(TickSeconds);
	TestFalse(TEXT("A stored input whose cost can no longer be paid leaves the buffer"), Fixture.ASC->GetBufferedInput().IsSet());

	Attack->bCanPayCost = true;
	Fixture.Unblock();
	Fixture.Advance(TickSeconds);
	TestEqual(TEXT("The dropped input does not run later"), Attack->ActivationCount, 0);
	return true;
}

bool FBFInputBufferDodgePolicyTest::RunTest(const FString& Parameters)
{
	const TCHAR* DodgeAbilityPaths[] = {
		TEXT("/Game/_BossFight/Player/Abilities/GA_Player_DodgeRoll.GA_Player_DodgeRoll_C"),
		TEXT("/Game/_BossFight/Player/Abilities/GA_Player_Backstep.GA_Player_Backstep_C"),
	};

	for (const TCHAR* Path : DodgeAbilityPaths)
	{
		const UClass* AbilityClass = LoadClass<UBFDodgeAbility>(nullptr, Path);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Path), AbilityClass))
		{
			continue;
		}
		const UBFDodgeAbility* Ability = GetDefault<UBFDodgeAbility>(AbilityClass);
		TestTrue(FString::Printf(TEXT("%s is held during an attack"), Path), Ability->InputBufferBlockingTags.HasTagExact(BFGameplayTags::State_Attack));
		TestTrue(FString::Printf(TEXT("%s is held during a dodge"), Path), Ability->InputBufferBlockingTags.HasTagExact(BFGameplayTags::State_Dodge));
		TestTrue(FString::Printf(TEXT("%s opens on the dodge cancel window"), Path), Ability->InputCancelWindowTag.MatchesTagExact(BFGameplayTags::State_CancelWindow_Dodge));
		TestTrue(FString::Printf(TEXT("%s waits for its cancel window when pressed in the dodge input window"), Path), Ability->InputWindowTag.MatchesTagExact(BFGameplayTags::State_InputWindow_Dodge));
		const FStructProperty* CancelProperty = FindFProperty<FStructProperty>(UGameplayAbility::StaticClass(), TEXT("CancelAbilitiesWithTag"));
		const FGameplayTagContainer* CancelTags = CancelProperty ? CancelProperty->ContainerPtrToValuePtr<FGameplayTagContainer>(Ability) : nullptr;
		TestTrue(FString::Printf(TEXT("%s cancels an attack"), Path), CancelTags && CancelTags->HasTagExact(BFGameplayTags::Ability_Player_Attack));
	}
	return true;
}

bool FBFInputBufferDodgeInputWindowPathTest::RunTest(const FString& Parameters)
{
	using namespace BFInputBufferTestData;

	constexpr float LongerThanValid = 0.6f;

	struct FPathFixture : FFixture
	{
		UBFTestBufferedDodgeAbility* Roll = nullptr;
		UBFTestBufferedAbility* Attack = nullptr;

		bool SpawnWithAbilities(FAutomationTestBase& Test)
		{
			if (!Spawn(Test))
			{
				return false;
			}
			Roll = Grant<UBFTestBufferedDodgeAbility>(BFGameplayTags::InputTag_Dodge_DodgeRoll);
			Attack = Grant<UBFTestBufferedAbility>(BFGameplayTags::InputTag_Attack_Light);
			return Test.TestNotNull(TEXT("Roll has an instance"), Roll) && Test.TestNotNull(TEXT("Attack has an instance"), Attack);
		}

		void PressRollInWindow()
		{
			Block();
			OpenDodgeInputWindow();
			ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		}
	};

	{
		FPathFixture Fixture;
		if (!Fixture.SpawnWithAbilities(*this))
		{
			return false;
		}
		Fixture.PressRollInWindow();
		TestTrue(TEXT("A roll pressed in the window waits for its cancel window"), Fixture.ASC->GetBufferedInput().IsSet() && Fixture.ASC->GetBufferedInput()->WaitsForCancelWindow());
		Fixture.Advance(LongerThanValid / 2.f);
		Fixture.CloseDodgeInputWindow();
		Fixture.Advance(LongerThanValid / 2.f);
		TestEqual(TEXT("It does not run before the dodge cancel window"), Fixture.Roll->ActivationCount, 0);
		TestTrue(TEXT("It is still held past the valid time and after the window closes"), Fixture.ASC->GetBufferedInput().IsSet());
		Fixture.OpenDodgeCancelWindow();
		Fixture.Advance(TickSeconds);
		TestEqual(TEXT("It runs in the frame the dodge cancel window opens"), Fixture.Roll->ActivationCount, 1);
		TestFalse(TEXT("The buffer is empty afterwards"), Fixture.ASC->GetBufferedInput().IsSet());
	}

	{
		FPathFixture Fixture;
		if (!Fixture.SpawnWithAbilities(*this))
		{
			return false;
		}
		Fixture.PressRollInWindow();
		Fixture.Advance(TickSeconds);
		Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
		TestTrue(TEXT("A light attack in the window replaces the roll"), Fixture.ASC->GetBufferedInput().IsSet() && Fixture.ASC->GetBufferedInput()->InputTag.MatchesTagExact(BFGameplayTags::InputTag_Attack_Light));
		TestFalse(TEXT("The light attack does not wait for a cancel window"), Fixture.ASC->GetBufferedInput().IsSet() && Fixture.ASC->GetBufferedInput()->WaitsForCancelWindow());
		Fixture.Advance(ValidSeconds + 0.1f);
		TestFalse(TEXT("The light attack expires on the valid time"), Fixture.ASC->GetBufferedInput().IsSet());
		Fixture.OpenCancelWindow();
		Fixture.OpenDodgeCancelWindow();
		Fixture.Advance(TickSeconds);
		TestEqual(TEXT("The replaced roll does not run"), Fixture.Roll->ActivationCount, 0);
		TestEqual(TEXT("The expired light attack does not run"), Fixture.Attack->ActivationCount, 0);
	}

	{
		FPathFixture Fixture;
		if (!Fixture.SpawnWithAbilities(*this))
		{
			return false;
		}
		Fixture.PressRollInWindow();
		Fixture.Advance(LongerThanValid);
		Fixture.CloseDodgeInputWindow();
		Fixture.Unblock();
		Fixture.Advance(TickSeconds);
		TestEqual(TEXT("A waiting roll runs in the frame the attack ends without a dodge cancel window"), Fixture.Roll->ActivationCount, 1);
	}

	{
		FPathFixture Fixture;
		if (!Fixture.SpawnWithAbilities(*this))
		{
			return false;
		}
		Fixture.PressRollInWindow();
		Fixture.Advance(LongerThanValid);
		Fixture.CloseDodgeInputWindow();
		Fixture.Unblock();
		Fixture.ASC->AddLooseGameplayTag(BFGameplayTags::State_Dodge);
		Fixture.Advance(TickSeconds);
		TestFalse(TEXT("If another state blocks when the attack ends, the roll expires on the time from its press"), Fixture.ASC->GetBufferedInput().IsSet());
		Fixture.ASC->RemoveLooseGameplayTag(BFGameplayTags::State_Dodge);
		Fixture.Advance(TickSeconds);
		TestEqual(TEXT("The expired roll does not run"), Fixture.Roll->ActivationCount, 0);
	}

	{
		FPathFixture Fixture;
		if (!Fixture.SpawnWithAbilities(*this))
		{
			return false;
		}
		Fixture.PressRollInWindow();
		Fixture.Advance(ValidSeconds - 0.15f);
		Fixture.CloseDodgeInputWindow();
		Fixture.Unblock();
		Fixture.ASC->AddLooseGameplayTag(BFGameplayTags::State_Dodge);
		Fixture.Advance(TickSeconds);
		TestTrue(TEXT("If another state blocks inside the valid time, the roll is still held"), Fixture.ASC->GetBufferedInput().IsSet() && !Fixture.ASC->GetBufferedInput()->WaitsForCancelWindow());
		Fixture.ASC->RemoveLooseGameplayTag(BFGameplayTags::State_Dodge);
		Fixture.Advance(TickSeconds);
		TestEqual(TEXT("It runs when that state ends inside the valid time"), Fixture.Roll->ActivationCount, 1);
	}

	{
		FPathFixture Fixture;
		if (!Fixture.SpawnWithAbilities(*this))
		{
			return false;
		}
		Fixture.PressRollInWindow();
		Fixture.Advance(LongerThanValid);
		Fixture.Roll->bCanPayCost = false;
		Fixture.OpenDodgeCancelWindow();
		Fixture.Advance(TickSeconds);
		TestEqual(TEXT("A waiting roll whose cost cannot be paid does not run"), Fixture.Roll->ActivationCount, 0);
		TestFalse(TEXT("It is dropped from the buffer"), Fixture.ASC->GetBufferedInput().IsSet());
	}

	{
		FPathFixture Fixture;
		if (!Fixture.SpawnWithAbilities(*this))
		{
			return false;
		}
		Fixture.Block();
		Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		TestFalse(TEXT("A roll pressed outside the window follows the valid time"), Fixture.ASC->GetBufferedInput().IsSet() && Fixture.ASC->GetBufferedInput()->WaitsForCancelWindow());
		Fixture.Advance(ValidSeconds + 0.1f);
		Fixture.OpenDodgeCancelWindow();
		Fixture.Advance(TickSeconds);
		TestEqual(TEXT("It expires before the cancel window"), Fixture.Roll->ActivationCount, 0);
	}

	{
		FPathFixture Fixture;
		if (!Fixture.SpawnWithAbilities(*this))
		{
			return false;
		}
		Fixture.ASC->AddLooseGameplayTag(BFGameplayTags::State_Dodge);
		Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		TestFalse(TEXT("A roll pressed during a dodge, which has no input window, follows the valid time"), Fixture.ASC->GetBufferedInput().IsSet() && Fixture.ASC->GetBufferedInput()->WaitsForCancelWindow());
	}
	return true;
}


bool FBFInputBufferChainStartWindowTest::RunTest(const FString& Parameters)
{
	using namespace BFInputBufferTestData;

	constexpr float LongerThanValid = 0.6f;
	constexpr int32 PreviousAttackInstance = 1;
	constexpr int32 NextAttackInstance = 2;
	const FGameplayTag DodgeInput = BFGameplayTags::State_InputWindow_Dodge;
	const UAnimMontage* NextAttack = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/_BossFight/Player/Animation/AM_Player_AttackLight_2.AM_Player_AttackLight_2"));
	if (!TestNotNull(TEXT("The second light attack montage loads"), NextAttack))
	{
		return false;
	}

	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		UBFTestBufferedDodgeAbility* Roll = Fixture.Grant<UBFTestBufferedDodgeAbility>(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		if (!TestNotNull(TEXT("Roll has an instance"), Roll))
		{
			return false;
		}
		UBFAbilitySystemComponent* ASC = Fixture.ASC;

		Fixture.Block();
		ASC->OpenMontageWindow(PreviousAttackInstance, DodgeInput);
		ASC->CloseMontageInstanceWindows(PreviousAttackInstance);
		ASC->OpenMontageWindowsAt(*NextAttack, 0.f, NextAttackInstance);
		TestEqual(TEXT("The next attack opens its dodge input window in the frame it starts"), ASC->GetTagCount(DodgeInput), 1);

		Fixture.Advance(TickSeconds);
		ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		TestTrue(TEXT("A roll pressed in the frame after the chain waits for the dodge cancel window"), ASC->GetBufferedInput().IsSet() && ASC->GetBufferedInput()->WaitsForCancelWindow());

		ASC->CloseMontageWindow(PreviousAttackInstance, DodgeInput);
		TestEqual(TEXT("The previous attack's late window end does not close the next attack's window"), ASC->GetTagCount(DodgeInput), 1);
		ASC->OpenMontageWindow(NextAttackInstance, DodgeInput);
		TestEqual(TEXT("The next attack's own notify begin does not count the window twice"), ASC->GetTagCount(DodgeInput), 1);

		Fixture.Advance(LongerThanValid);
		ASC->CloseMontageWindow(NextAttackInstance, DodgeInput);
		TestEqual(TEXT("The notify end closes the window"), ASC->GetTagCount(DodgeInput), 0);
		TestEqual(TEXT("The roll does not run before the dodge cancel window"), Roll->ActivationCount, 0);
		TestTrue(TEXT("The roll is still held past the valid time"), ASC->GetBufferedInput().IsSet());

		Fixture.OpenDodgeCancelWindow();
		Fixture.Advance(TickSeconds);
		TestEqual(TEXT("The roll runs in the frame the dodge cancel window opens"), Roll->ActivationCount, 1);
	}

	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		UBFAbilitySystemComponent* ASC = Fixture.ASC;

		ASC->OpenMontageWindowsAt(*NextAttack, 0.f, NextAttackInstance);
		const FGameplayTagContainer StartWindows = UBFAnimNotifyState_GrantTag::GetTagsOpenAt(*NextAttack, 0.f);
		TestFalse(TEXT("The attack opens windows at its start"), StartWindows.IsEmpty());
		ASC->CloseMontageInstanceWindows(NextAttackInstance);
		bool bAnyLeft = false;
		for (const FGameplayTag& Tag : StartWindows)
		{
			bAnyLeft |= ASC->GetTagCount(Tag) > 0 || ASC->IsMontageWindowOpen(NextAttackInstance, Tag);
		}
		TestFalse(TEXT("No window opened at the start is left after the attack ends"), bAnyLeft);
		TestEqual(TEXT("The window record is empty after the attack ends"), ASC->GetOpenMontageWindowsForTest().Num(), 0);

		ASC->CloseMontageWindow(NextAttackInstance, DodgeInput);
		ASC->OpenMontageWindow(NextAttackInstance + 1, DodgeInput);
		TestEqual(TEXT("A late window end after the attack ends does not take a count from a later window"), ASC->GetTagCount(DodgeInput), 1);
	}
	return true;
}

#endif
