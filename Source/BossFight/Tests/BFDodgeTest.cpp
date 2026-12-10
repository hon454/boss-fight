#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFAnimNotifyState_GrantTag.h"
#include "AbilitySystem/BFDodgeAbility.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFPlayerMovementRules.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/BFTestMontageWindows.h"
#include "Tests/BFTestStaminaCheat.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeRestartRuleTest, "BossFight.MovementAndCamera.DodgeRestart.Rule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeMontageWindowsTest, "BossFight.MovementAndCamera.DodgeRestart.MontageWindows",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeRestartTimingTest, "BossFight.MovementAndCamera.DodgeRestart.Timing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeRestartOncePerWindowTest, "BossFight.MovementAndCamera.DodgeRestart.OncePerWindow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeRestartCrossTest, "BossFight.MovementAndCamera.DodgeRestart.RollAndBackstep",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeRestartIFramesTest, "BossFight.MovementAndCamera.DodgeRestart.IFrames",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeRollAttackBufferTest, "BossFight.MovementAndCamera.DodgeRestart.AttackBuffer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDodgeTestData
{
	using BFTestMontageWindows::FBFTestMontageWindow;
	using BFTestMontageWindows::ReadGrantTagWindows;

	const TCHAR* PlayerCharacterClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* DodgeRollAbilityClassPath = TEXT("/Game/_BossFight/Player/Abilities/GA_Player_DodgeRoll.GA_Player_DodgeRoll_C");
	const TCHAR* BackstepAbilityClassPath = TEXT("/Game/_BossFight/Player/Abilities/GA_Player_Backstep.GA_Player_Backstep_C");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float WindowTolerance = 0.002f;
	constexpr float TimingTolerance = 0.03f;

	constexpr float RollDodgeCancelSeconds = 0.767f;
	constexpr float RollAttackCancelSeconds = 0.733f;
	constexpr float RollMoveCancelSeconds = 0.800f;
	constexpr float RollIFramesSeconds = 0.43f;
	constexpr float BackstepAttackCancelSeconds = 0.550f;
	constexpr float BackstepDodgeCancelSeconds = 0.583f;
	constexpr float BackstepMoveCancelSeconds = 0.617f;
	constexpr float BackstepIFramesSeconds = 0.25f;
	constexpr float DodgeInputStartSeconds = 0.2f;
	constexpr float MashIntervalSeconds = 0.1f;
	constexpr int32 MashPresses = 7;
	constexpr float MinMashStartGapSeconds = 0.717f;
	constexpr float IFramesToleranceSeconds = 0.02f;
	constexpr float RestartPressSeconds = 0.3f;
	// A Light Attack pressed during a roll has no input window, so it follows the 0.35 s buffer validity (DA_Combat).
	// 0.10 s is 0.63 s before the attack cancel window and expires; 0.47 s is 0.26 s before it and runs there.
	constexpr float EarlyAttackPressSeconds = 0.10f;
	constexpr float LateAttackPressSeconds = 0.47f;
	constexpr float RollEndSeconds = 1.2f;
	const TCHAR* LightAttackAbilityClassName = TEXT("GA_Player_AttackLight_C");

	struct FActivation
	{
		double Seconds = 0.0;
		FString Ability;
	};

	struct FPressTickFunction : public FTickFunction
	{
		TFunction<void()> Action;

		virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent) override
		{
			if (Action)
			{
				TFunction<void()> Pending = MoveTemp(Action);
				Action = nullptr;
				Pending();
			}
		}

		virtual FString DiagnosticMessage() override { return TEXT("BFDodgeTest press"); }
	};

	struct FFixture
	{
		FBFScopedStaminaCostWaive CheatOff{0};
		FBFTestWorld World;
		ABFPlayerCharacter* Player = nullptr;
		UBFAbilitySystemComponent* ASC = nullptr;
		TArray<FActivation> Activations;
		int32 StaminaSpends = 0;
		double StartSeconds = 0.0;
		FPressTickFunction PressTick;

		~FFixture()
		{
			if (PressTick.IsTickFunctionRegistered())
			{
				PressTick.UnRegisterTickFunction();
			}
		}

		bool Spawn(FAutomationTestBase& Test)
		{
			UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerCharacterClassPath);
			if (!Test.TestNotNull(TEXT("Player blueprint loads"), PlayerClass))
			{
				return false;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Player = World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform::Identity, Params);
			if (!Test.TestNotNull(TEXT("Player blueprint spawns"), Player))
			{
				return false;
			}
			ASC = Player->GetBFAbilitySystemComponent();
			PressTick.TickGroup = TG_PrePhysics;
			PressTick.bCanEverTick = true;
			PressTick.RegisterTickFunction(World.Get()->PersistentLevel);
			Player->GetCharacterMovement()->PrimaryComponentTick.AddPrerequisite(Player, PressTick);
			Player->GetMesh()->PrimaryComponentTick.AddPrerequisite(Player, PressTick);
			ASC->AbilityActivatedCallbacks.AddLambda([this](UGameplayAbility* Ability)
			{
				Activations.Add({ Now(), Ability ? Ability->GetClass()->GetName() : FString() });
			});
			ASC->GetGameplayAttributeValueChangeDelegate(UBFPlayerAttributeSet::GetStaminaAttribute()).AddLambda([this](const FOnAttributeChangeData& Change)
			{
				if (Change.NewValue < Change.OldValue)
				{
					++StaminaSpends;
				}
			});
			return Test.TestFalse(TEXT("The cheat is off for the test"), ASC->IsStaminaCostWaived());
		}

		double Now() const { return World.Get()->GetTimeSeconds() - StartSeconds; }

		void Press(const FGameplayTag& InputTag)
		{
			ASC->AbilityInputTagPressed(InputTag);
			ASC->AbilityInputTagReleased(InputTag);
		}

		// The first press runs inside a frame, before movement and animation, as a real press does. A press between world
		// ticks starts its montage one tick late and shifts every later start by a frame.
		void Begin(const FGameplayTag& InputTag)
		{
			StartSeconds = World.Get()->GetTimeSeconds();
			PressInFrame(InputTag);
		}

		double StartGap() const
		{
			return Activations[1].Seconds - Activations[0].Seconds;
		}

		void PressInFrame(const FGameplayTag& InputTag)
		{
			PressTick.Action = [this, InputTag]() { Press(InputTag); };
			Tick();
		}

		void Tick()
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
		}

		void AdvanceTo(double Seconds)
		{
			while (Now() + TickSeconds * 0.5 < Seconds)
			{
				Tick();
			}
		}

		bool HasIFrames() const
		{
			return ASC->HasMatchingGameplayTag(BFGameplayTags::State_IFrames);
		}

		double MeasureIFramesFrom(double ActivatedAt)
		{
			while (HasIFrames() && Now() < ActivatedAt + 1.0)
			{
				Tick();
			}
			return Now() - ActivatedAt;
		}

		void AdvanceUntilActivations(int32 Count, double MaxSeconds)
		{
			while (Activations.Num() < Count && Now() < MaxSeconds)
			{
				Tick();
			}
		}
	};

	struct FExpectedDodgeWindows
	{
		float AttackCancel = 0.f;
		float DodgeCancel = 0.f;
		float MoveCancel = 0.f;
		float IFrames = 0.f;
	};

	void TestDodgeMontage(FAutomationTestBase& Test, const UAnimMontage* Montage, const FExpectedDodgeWindows& Expected)
	{
		if (!Test.TestNotNull(TEXT("Dodge montage exists"), Montage))
		{
			return;
		}
		const FString Name = Montage->GetName();
		const float Length = Montage->GetPlayLength();
		const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows = ReadGrantTagWindows(*Montage);
		const auto ExpectWindow = [&](const FGameplayTag& Tag, float Start, float End)
		{
			const TArray<FBFTestMontageWindow>* Found = Windows.Find(Tag);
			if (!Test.TestEqual(FString::Printf(TEXT("%s has one %s window"), *Name, *Tag.ToString()), Found ? Found->Num() : 0, 1))
			{
				return;
			}
			Test.TestEqual(FString::Printf(TEXT("%s: %s starts"), *Name, *Tag.ToString()), (*Found)[0].Start, Start, WindowTolerance);
			Test.TestEqual(FString::Printf(TEXT("%s: %s ends"), *Name, *Tag.ToString()), (*Found)[0].End, End, WindowTolerance);
		};
		ExpectWindow(BFGameplayTags::State_CancelWindow_Attack, Expected.AttackCancel, Length);
		ExpectWindow(BFGameplayTags::State_CancelWindow_Dodge, Expected.DodgeCancel, Length);
		ExpectWindow(BFGameplayTags::State_CancelWindow_Move, Expected.MoveCancel, Length);
		ExpectWindow(BFGameplayTags::State_InputWindow_Dodge, DodgeInputStartSeconds, Expected.DodgeCancel);
		ExpectWindow(BFGameplayTags::State_IFrames, 0.f, Expected.IFrames);

		const FGameplayTagContainer AtStart = UBFAnimNotifyState_GrantTag::GetTagsOpenAt(*Montage, 0.f);
		Test.TestFalse(FString::Printf(TEXT("%s: the dodge input window is not open at the start"), *Name), AtStart.HasTagExact(BFGameplayTags::State_InputWindow_Dodge));
		Test.TestFalse(FString::Printf(TEXT("%s: no cancel window is open at the start"), *Name),
			AtStart.HasTagExact(BFGameplayTags::State_CancelWindow_Attack) || AtStart.HasTagExact(BFGameplayTags::State_CancelWindow_Dodge) || AtStart.HasTagExact(BFGameplayTags::State_CancelWindow_Move));
	}

	void TestDodgeStartsWithoutAttackWindows(FAutomationTestBase& Test, const FGameplayTag& DodgeInput, const FString& Name)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(Test))
		{
			return;
		}
		Fixture.Begin(BFGameplayTags::InputTag_Attack_Light);
		while (!Fixture.ASC->HasMatchingGameplayTag(BFGameplayTags::State_CancelWindow_Dodge) && Fixture.Now() < RollEndSeconds)
		{
			Fixture.Tick();
		}
		const UAnimInstance* AnimInstance = Fixture.Player->GetMesh()->GetAnimInstance();
		const UAnimMontage* AttackMontage = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
		const FAnimMontageInstance* AttackInstance = AnimInstance && AttackMontage ? AnimInstance->GetActiveInstanceForMontage(AttackMontage) : nullptr;
		if (!Test.TestNotNull(FString::Printf(TEXT("%s: the light attack opens its dodge cancel window"), *Name), AttackInstance))
		{
			return;
		}
		const int32 AttackInstanceID = AttackInstance->GetInstanceID();
		Fixture.PressInFrame(DodgeInput);
		Test.TestEqual(FString::Printf(TEXT("%s starts from the light attack's dodge cancel window"), *Name), Fixture.Activations.Num(), 2);
		for (const FGameplayTag Tag : { FGameplayTag(BFGameplayTags::State_CancelWindow_Attack), FGameplayTag(BFGameplayTags::State_CancelWindow_Dodge), FGameplayTag(BFGameplayTags::State_CancelWindow_Move), FGameplayTag(BFGameplayTags::State_InputWindow_Dodge) })
		{
			Test.TestEqual(FString::Printf(TEXT("%s starts without %s open"), *Name, *Tag.ToString()), Fixture.ASC->GetTagCount(Tag), 0);
		}
		int32 AttackWindows = 0;
		for (const TPair<int32, FGameplayTag>& Window : Fixture.ASC->GetOpenMontageWindowsForTest())
		{
			AttackWindows += Window.Key == AttackInstanceID ? 1 : 0;
		}
		Test.TestEqual(FString::Printf(TEXT("%s starts with no window of the light attack's montage instance"), *Name), AttackWindows, 0);
	}
}

bool FBFDodgeRestartRuleTest::RunTest(const FString& Parameters)
{
	using BFPlayerMovementRules::CanStartDodge;

	const FGameplayTag Dodge = BFGameplayTags::State_Dodge;
	const FGameplayTag Window = BFGameplayTags::State_CancelWindow_Dodge;

	FGameplayTagContainer Idle;
	FGameplayTagContainer Dodging(Dodge);
	FGameplayTagContainer DodgingInWindow(Dodge);
	DodgingInWindow.AddTag(Window);
	FGameplayTagContainer Attacking(BFGameplayTags::State_Attack);

	TestTrue(TEXT("A dodge starts when no dodge is in progress"), CanStartDodge(Idle, Dodge, Window));
	TestFalse(TEXT("A dodge does not start during a dodge before its cancel window"), CanStartDodge(Dodging, Dodge, Window));
	TestTrue(TEXT("A dodge starts during a dodge in its cancel window"), CanStartDodge(DodgingInWindow, Dodge, Window));
	TestTrue(TEXT("An attack does not block the dodge rule"), CanStartDodge(Attacking, Dodge, Window));
	TestFalse(TEXT("Without a cancel window tag a dodge never restarts"), CanStartDodge(DodgingInWindow, Dodge, FGameplayTag()));
	return true;
}

bool FBFDodgeMontageWindowsTest::RunTest(const FString& Parameters)
{
	using namespace BFDodgeTestData;

	const UClass* RollClass = LoadClass<UBFDodgeAbility>(nullptr, DodgeRollAbilityClassPath);
	const UClass* BackstepClass = LoadClass<UBFDodgeAbility>(nullptr, BackstepAbilityClassPath);
	if (!TestNotNull(TEXT("Dodge Roll ability loads"), RollClass) || !TestNotNull(TEXT("Backstep ability loads"), BackstepClass))
	{
		return false;
	}

	const UBFDodgeAbility* Roll = GetDefault<UBFDodgeAbility>(RollClass);
	const FExpectedDodgeWindows RollWindows{ RollAttackCancelSeconds, RollDodgeCancelSeconds, RollMoveCancelSeconds, RollIFramesSeconds };
	TestDodgeMontage(*this, Roll->DodgeMontage, RollWindows);
	TestEqual(TEXT("The Dodge Roll has five lock-on montages (F, R, L, BR, BL)"), Roll->LockOnDodgeRollMontages.Num(), 5);
	for (const TPair<EBFDodgeRollDirection, TObjectPtr<UAnimMontage>>& LockOn : Roll->LockOnDodgeRollMontages)
	{
		TestDodgeMontage(*this, LockOn.Value, RollWindows);
	}

	const UBFDodgeAbility* Backstep = GetDefault<UBFDodgeAbility>(BackstepClass);
	TestDodgeMontage(*this, Backstep->DodgeMontage, { BackstepAttackCancelSeconds, BackstepDodgeCancelSeconds, BackstepMoveCancelSeconds, BackstepIFramesSeconds });

	for (const UBFDodgeAbility* Ability : { Roll, Backstep })
	{
		const FString Name = Ability->GetClass()->GetName();
		const FStructProperty* BlockedProperty = FindFProperty<FStructProperty>(UGameplayAbility::StaticClass(), TEXT("ActivationBlockedTags"));
		const FGameplayTagContainer* BlockedTags = BlockedProperty ? BlockedProperty->ContainerPtrToValuePtr<FGameplayTagContainer>(Ability) : nullptr;
		TestTrue(FString::Printf(TEXT("%s is not blocked by State.Dodge"), *Name), BlockedTags && !BlockedTags->HasTagExact(BFGameplayTags::State_Dodge));
		const FStructProperty* CancelProperty = FindFProperty<FStructProperty>(UGameplayAbility::StaticClass(), TEXT("CancelAbilitiesWithTag"));
		const FGameplayTagContainer* CancelTags = CancelProperty ? CancelProperty->ContainerPtrToValuePtr<FGameplayTagContainer>(Ability) : nullptr;
		TestTrue(FString::Printf(TEXT("%s cancels the Dodge Roll"), *Name), CancelTags && CancelTags->HasTagExact(BFGameplayTags::Ability_Player_Dodge_DodgeRoll));
		TestTrue(FString::Printf(TEXT("%s cancels the Backstep"), *Name), CancelTags && CancelTags->HasTagExact(BFGameplayTags::Ability_Player_Dodge_Backstep));
	}
	TestDodgeStartsWithoutAttackWindows(*this, BFGameplayTags::InputTag_Dodge_DodgeRoll, Roll->GetClass()->GetName());
	TestDodgeStartsWithoutAttackWindows(*this, BFGameplayTags::InputTag_Dodge_Backstep, Backstep->GetClass()->GetName());
	return true;
}

bool FBFDodgeRestartTimingTest::RunTest(const FString& Parameters)
{
	using namespace BFDodgeTestData;

	const float EarlyPresses[] = { 0.25f, 0.40f, 0.65f };
	for (const float PressSeconds : EarlyPresses)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.Begin(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		Fixture.AdvanceTo(PressSeconds);
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		TestEqual(FString::Printf(TEXT("A roll pressed at %.2f s does not restart at once"), PressSeconds), Fixture.Activations.Num(), 1);
		Fixture.AdvanceUntilActivations(2, 2.0);
		if (TestEqual(FString::Printf(TEXT("A roll pressed at %.2f s restarts the roll"), PressSeconds), Fixture.Activations.Num(), 2))
		{
			TestEqual(FString::Printf(TEXT("A roll pressed at %.2f s starts at the dodge cancel window"), PressSeconds), Fixture.StartGap(), double(RollDodgeCancelSeconds), double(TimingTolerance));
		}
		TestEqual(FString::Printf(TEXT("Press at %.2f s: Stamina is spent once per roll"), PressSeconds), Fixture.StaminaSpends, Fixture.Activations.Num());
		TestTrue(TEXT("The restarted roll carries I-Frames"), Fixture.ASC->HasMatchingGameplayTag(BFGameplayTags::State_IFrames));
	}

	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.Begin(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		Fixture.AdvanceTo(0.10);
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		Fixture.AdvanceTo(RollEndSeconds);
		TestEqual(TEXT("A roll pressed before the dodge input window opens expires"), Fixture.Activations.Num(), 1);
	}

	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		constexpr float LatePressSeconds = 0.85f;
		Fixture.Begin(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		Fixture.AdvanceTo(LatePressSeconds);
		const double PressedAt = Fixture.Now();
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		if (TestEqual(TEXT("A roll pressed after the dodge cancel window opens restarts at once"), Fixture.Activations.Num(), 2))
		{
			TestEqual(TEXT("It starts in the frame it is pressed"), Fixture.Activations[1].Seconds, PressedAt, 0.001);
		}
	}
	return true;
}

bool FBFDodgeRestartOncePerWindowTest::RunTest(const FString& Parameters)
{
	using namespace BFDodgeTestData;

	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.Begin(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		for (int32 Index = 1; Index < MashPresses; ++Index)
		{
			Fixture.AdvanceTo(Index * MashIntervalSeconds);
			Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		}
		Fixture.AdvanceTo(3.0);
		TestTrue(TEXT("Mashing restarts the roll"), Fixture.Activations.Num() >= 2);
		for (int32 Index = 1; Index < Fixture.Activations.Num(); ++Index)
		{
			const double Gap = Fixture.Activations[Index].Seconds - Fixture.Activations[Index - 1].Seconds;
			TestTrue(FString::Printf(TEXT("Mashed roll %d starts %.4f s after the previous one, at least %.2f s"), Index + 1, Gap, MinMashStartGapSeconds), Gap >= MinMashStartGapSeconds);
		}
		TestEqual(TEXT("Mashing spends Stamina once per roll"), Fixture.StaminaSpends, Fixture.Activations.Num());
	}

	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.Begin(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		while (!Fixture.ASC->HasMatchingGameplayTag(BFGameplayTags::State_CancelWindow_Dodge) && Fixture.Now() < RollEndSeconds)
		{
			Fixture.Tick();
		}
		const UAnimInstance* AnimInstance = Fixture.Player->GetMesh()->GetAnimInstance();
		const UAnimMontage* OldMontage = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
		const FAnimMontageInstance* OldInstance = AnimInstance && OldMontage ? AnimInstance->GetActiveInstanceForMontage(OldMontage) : nullptr;
		const int32 OldInstanceID = OldInstance ? OldInstance->GetInstanceID() : INDEX_NONE;
		TestTrue(TEXT("The roll opens its own dodge cancel window"), OldInstanceID != INDEX_NONE && Fixture.ASC->IsMontageWindowOpen(OldInstanceID, BFGameplayTags::State_CancelWindow_Dodge));
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		TestEqual(TEXT("A roll in an open dodge cancel window restarts"), Fixture.Activations.Num(), 2);
		TestFalse(TEXT("The restarted roll does not keep the old dodge cancel window"), Fixture.ASC->HasMatchingGameplayTag(BFGameplayTags::State_CancelWindow_Dodge));
		TestFalse(TEXT("The restarted roll does not keep the old dodge input window"), Fixture.ASC->HasMatchingGameplayTag(BFGameplayTags::State_InputWindow_Dodge));
		int32 OldInstanceWindows = 0;
		for (const TPair<int32, FGameplayTag>& Window : Fixture.ASC->GetOpenMontageWindowsForTest())
		{
			OldInstanceWindows += Window.Key == OldInstanceID ? 1 : 0;
		}
		TestEqual(TEXT("No window of the old roll's montage instance is left after the restart"), OldInstanceWindows, 0);
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		Fixture.Tick();
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		Fixture.Tick();
		TestEqual(TEXT("Presses right after a restart do not restart again"), Fixture.Activations.Num(), 2);
		TestEqual(TEXT("Stamina is spent once per roll"), Fixture.StaminaSpends, 2);
	}
	return true;
}

bool FBFDodgeRestartCrossTest::RunTest(const FString& Parameters)
{
	using namespace BFDodgeTestData;

	struct FCase
	{
		const TCHAR* Name;
		FGameplayTag First;
		FGameplayTag Second;
		float WindowSeconds;
		const TCHAR* SecondClass;
	};
	const FCase Cases[] = {
		{ TEXT("Dodge Roll to Backstep"), BFGameplayTags::InputTag_Dodge_DodgeRoll, BFGameplayTags::InputTag_Dodge_Backstep, RollDodgeCancelSeconds, TEXT("GA_Player_Backstep_C") },
		{ TEXT("Backstep to Dodge Roll"), BFGameplayTags::InputTag_Dodge_Backstep, BFGameplayTags::InputTag_Dodge_DodgeRoll, BackstepDodgeCancelSeconds, TEXT("GA_Player_DodgeRoll_C") },
		{ TEXT("Backstep to Backstep"), BFGameplayTags::InputTag_Dodge_Backstep, BFGameplayTags::InputTag_Dodge_Backstep, BackstepDodgeCancelSeconds, TEXT("GA_Player_Backstep_C") },
	};

	for (const FCase& Case : Cases)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.Begin(Case.First);
		Fixture.AdvanceTo(RestartPressSeconds);
		Fixture.Press(Case.Second);
		Fixture.AdvanceUntilActivations(2, 2.0);
		if (!TestEqual(FString::Printf(TEXT("%s: the second dodge starts"), Case.Name), Fixture.Activations.Num(), 2))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s: the second dodge is the pressed one"), Case.Name), Fixture.Activations[1].Ability, FString(Case.SecondClass));
		TestEqual(FString::Printf(TEXT("%s: it starts at the dodge cancel window"), Case.Name), Fixture.StartGap(), double(Case.WindowSeconds), double(TimingTolerance));
		Fixture.Tick();
		TestEqual(FString::Printf(TEXT("%s: one State.Dodge remains"), Case.Name), Fixture.ASC->GetTagCount(BFGameplayTags::State_Dodge), 1);
		TestEqual(FString::Printf(TEXT("%s: Stamina is spent once per dodge"), Case.Name), Fixture.StaminaSpends, 2);
	}
	return true;
}

bool FBFDodgeRestartIFramesTest::RunTest(const FString& Parameters)
{
	using namespace BFDodgeTestData;

	struct FCase
	{
		const TCHAR* Name;
		FGameplayTag First;
		FGameplayTag Second;
		float IFramesSeconds;
	};
	const FCase Cases[] = {
		{ TEXT("Dodge Roll to Dodge Roll"), BFGameplayTags::InputTag_Dodge_DodgeRoll, BFGameplayTags::InputTag_Dodge_DodgeRoll, RollIFramesSeconds },
		{ TEXT("Backstep to Dodge Roll"), BFGameplayTags::InputTag_Dodge_Backstep, BFGameplayTags::InputTag_Dodge_DodgeRoll, RollIFramesSeconds },
		{ TEXT("Backstep to Backstep"), BFGameplayTags::InputTag_Dodge_Backstep, BFGameplayTags::InputTag_Dodge_Backstep, BackstepIFramesSeconds },
		{ TEXT("Dodge Roll to Backstep"), BFGameplayTags::InputTag_Dodge_DodgeRoll, BFGameplayTags::InputTag_Dodge_Backstep, BackstepIFramesSeconds },
	};

	for (const FCase& Case : Cases)
	{
		FFixture Single;
		if (!Single.Spawn(*this))
		{
			return false;
		}
		Single.StartSeconds = Single.World.Get()->GetTimeSeconds();
		Single.PressInFrame(Case.Second);
		if (!TestEqual(FString::Printf(TEXT("%s: a single press starts"), Case.Name), Single.Activations.Num(), 1)
			|| !TestTrue(FString::Printf(TEXT("%s: a single press grants I-Frames in its frame"), Case.Name), Single.HasIFrames()))
		{
			continue;
		}
		const double SingleSeconds = Single.MeasureIFramesFrom(Single.Activations[0].Seconds);
		TestEqual(FString::Printf(TEXT("%s: single I-Frames"), Case.Name), SingleSeconds, double(Case.IFramesSeconds), double(IFramesToleranceSeconds));

		FFixture Restart;
		if (!Restart.Spawn(*this))
		{
			return false;
		}
		Restart.StartSeconds = Restart.World.Get()->GetTimeSeconds();
		Restart.PressInFrame(Case.First);
		Restart.AdvanceTo(RestartPressSeconds);
		Restart.Press(Case.Second);
		Restart.AdvanceUntilActivations(2, 2.0);
		if (!TestEqual(FString::Printf(TEXT("%s: the buffered dodge starts"), Case.Name), Restart.Activations.Num(), 2))
		{
			continue;
		}
		const double RestartSeconds = Restart.MeasureIFramesFrom(Restart.Activations[1].Seconds);
		TestEqual(FString::Printf(TEXT("%s: restarted I-Frames from the activation frame"), Case.Name), RestartSeconds, double(Case.IFramesSeconds), double(IFramesToleranceSeconds));
		TestEqual(FString::Printf(TEXT("%s: restarted I-Frames match a single press"), Case.Name), RestartSeconds, SingleSeconds, double(TickSeconds * 0.5f));
	}
	return true;
}


bool FBFDodgeRollAttackBufferTest::RunTest(const FString& Parameters)
{
	using namespace BFDodgeTestData;

	auto CountAttacks = [](const FFixture& Fixture)
	{
		int32 Count = 0;
		for (const FActivation& Activation : Fixture.Activations)
		{
			Count += Activation.Ability == LightAttackAbilityClassName ? 1 : 0;
		}
		return Count;
	};

	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.Begin(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		Fixture.AdvanceTo(EarlyAttackPressSeconds);
		Fixture.Press(BFGameplayTags::InputTag_Attack_Light);
		TestTrue(TEXT("A Light Attack pressed early in a roll is held"), Fixture.ASC->GetBufferedInput().IsSet());
		Fixture.AdvanceTo(RollEndSeconds);
		TestEqual(TEXT("A Light Attack pressed at 0.10 s expires before the attack cancel window"), CountAttacks(Fixture), 0);
		TestFalse(TEXT("Nothing is held after it expires"), Fixture.ASC->GetBufferedInput().IsSet());
	}

	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.Begin(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		Fixture.AdvanceTo(LateAttackPressSeconds);
		Fixture.Press(BFGameplayTags::InputTag_Attack_Light);
		TestEqual(TEXT("A Light Attack pressed at 0.47 s does not start at once"), CountAttacks(Fixture), 0);
		Fixture.AdvanceUntilActivations(2, RollEndSeconds);
		if (TestEqual(TEXT("A Light Attack pressed at 0.47 s starts"), Fixture.Activations.Num(), 2))
		{
			TestEqual(TEXT("The second activation is Light Attack 1"), Fixture.Activations[1].Ability, FString(LightAttackAbilityClassName));
			TestEqual(TEXT("It starts at the roll's attack cancel window"), Fixture.StartGap(), double(RollAttackCancelSeconds), double(TimingTolerance));
		}
	}
	return true;
}

#endif
