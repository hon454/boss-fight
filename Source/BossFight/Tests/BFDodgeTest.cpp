#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFAnimNotifyState_GrantTag.h"
#include "AbilitySystem/BFDodgeAbility.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Animation/AnimMontage.h"
#include "Character/BFPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/BFTestMontageWindows.h"
#include "Tests/BFTestStaminaCheat.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeMontageWindowsTest, "BossFight.MovementAndCamera.DodgeRestart.MontageWindows",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeRestartTimingTest, "BossFight.MovementAndCamera.DodgeRestart.Timing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeRestartOncePerWindowTest, "BossFight.MovementAndCamera.DodgeRestart.OncePerWindow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeRestartIFramesTest, "BossFight.MovementAndCamera.DodgeRestart.IFrames",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDodgeRollAttackBufferTest, "BossFight.MovementAndCamera.DodgeRestart.AttackBuffer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDodgeTestData
{
	using BFTestMontageWindows::FBFTestMontageWindow;
	using BFTestMontageWindows::FindWindow;
	using BFTestMontageWindows::ReadGrantTagWindows;

	const TCHAR* PlayerCharacterClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* DodgeRollAbilityClassPath = TEXT("/Game/_BossFight/Player/Abilities/GA_Player_DodgeRoll.GA_Player_DodgeRoll_C");
	const TCHAR* BackstepAbilityClassPath = TEXT("/Game/_BossFight/Player/Abilities/GA_Player_Backstep.GA_Player_Backstep_C");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float WindowTolerance = 0.002f;
	constexpr float TimingTolerance = 0.03f;

	constexpr float MashIntervalSeconds = 0.1f;
	constexpr int32 MashPresses = 7;
	constexpr float MashStartGapTolerance = 0.05f;
	constexpr float IFramesToleranceSeconds = 0.02f;
	constexpr float RestartPressSeconds = 0.3f;
	// A Light Attack pressed during a roll has no input window, so it follows the 0.35 s buffer validity (DA_Combat).
	// The early press expires before the attack cancel window, and the late one is still held when it opens.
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

	const UAnimMontage* LoadDodgeMontage(const FGameplayTag& InputTag)
	{
		const TCHAR* Path = InputTag == BFGameplayTags::InputTag_Dodge_DodgeRoll ? DodgeRollAbilityClassPath : BackstepAbilityClassPath;
		const UClass* AbilityClass = LoadClass<UBFDodgeAbility>(nullptr, Path);
		return AbilityClass ? GetDefault<UBFDodgeAbility>(AbilityClass)->DodgeMontage.Get() : nullptr;
	}

	void TestDodgeMontage(FAutomationTestBase& Test, const UAnimMontage* Montage)
	{
		if (!Test.TestNotNull(TEXT("Dodge montage exists"), Montage))
		{
			return;
		}
		const FString Name = Montage->GetName();
		const float Length = Montage->GetPlayLength();
		const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows = ReadGrantTagWindows(*Montage);
		const auto FindOne = [&](const FGameplayTag& Tag)
		{
			const TArray<FBFTestMontageWindow> Found = Windows.FindRef(Tag);
			return Test.TestEqual(FString::Printf(TEXT("%s has one %s window"), *Name, *Tag.ToString()), Found.Num(), 1) ? Found[0] : FBFTestMontageWindow();
		};
		const FBFTestMontageWindow IFrames = FindOne(BFGameplayTags::State_IFrames);
		const FBFTestMontageWindow Input = FindOne(BFGameplayTags::State_InputWindow_Dodge);
		const FBFTestMontageWindow Attack = FindOne(BFGameplayTags::State_CancelWindow_Attack);
		const FBFTestMontageWindow Dodge = FindOne(BFGameplayTags::State_CancelWindow_Dodge);
		const FBFTestMontageWindow Move = FindOne(BFGameplayTags::State_CancelWindow_Move);
		Test.TestEqual(FString::Printf(TEXT("%s: the I-Frames start with the montage"), *Name), IFrames.Start, 0.f, WindowTolerance);
		Test.TestTrue(FString::Printf(TEXT("%s: the I-Frames end before the first cancel window"), *Name), IFrames.End > IFrames.Start && IFrames.End < Attack.Start);
		Test.TestTrue(FString::Printf(TEXT("%s: the attack, the dodge and the move open in this order"), *Name), Attack.Start < Dodge.Start && Dodge.Start < Move.Start);
		Test.TestEqual(FString::Printf(TEXT("%s: the dodge input window ends when the dodge opens"), *Name), Input.End, Dodge.Start, WindowTolerance);
		for (const FBFTestMontageWindow& Cancel : { Attack, Dodge, Move })
		{
			Test.TestEqual(FString::Printf(TEXT("%s: a cancel window lasts to the montage end"), *Name), Cancel.End, Length, WindowTolerance);
		}

		const FGameplayTagContainer AtStart = UBFAnimNotifyState_GrantTag::GetTagsOpenAt(*Montage, 0.f);
		Test.TestFalse(FString::Printf(TEXT("%s: the dodge input window is not open at the start"), *Name), AtStart.HasTagExact(BFGameplayTags::State_InputWindow_Dodge));
		Test.TestFalse(FString::Printf(TEXT("%s: no cancel window is open at the start"), *Name), AtStart.HasTag(BFGameplayTags::State_CancelWindow));
	}

	void TestSameWindows(FAutomationTestBase& Test, const UAnimMontage& Montage, const UAnimMontage& Base)
	{
		const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows = ReadGrantTagWindows(Montage);
		for (const TPair<FGameplayTag, TArray<FBFTestMontageWindow>>& Expected : ReadGrantTagWindows(Base))
		{
			const FString Name = FString::Printf(TEXT("%s: %s"), *Montage.GetName(), *Expected.Key.ToString());
			const TArray<FBFTestMontageWindow> Found = Windows.FindRef(Expected.Key);
			if (Test.TestEqual(Name + TEXT(" has as many windows as the free roll"), Found.Num(), Expected.Value.Num()))
			{
				for (int32 Index = 0; Index < Found.Num(); ++Index)
				{
					Test.TestEqual(Name + TEXT(" opens as in the free roll"), Found[Index].Start, Expected.Value[Index].Start, WindowTolerance);
					Test.TestEqual(Name + TEXT(" closes as in the free roll"), Found[Index].End, Expected.Value[Index].End, WindowTolerance);
				}
			}
		}
	}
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
	TestDodgeMontage(*this, Roll->DodgeMontage);
	TestEqual(TEXT("The Dodge Roll has five lock-on montages (F, R, L, BR, BL)"), Roll->LockOnDodgeRollMontages.Num(), 5);
	for (const TPair<EBFDodgeRollDirection, TObjectPtr<UAnimMontage>>& LockOn : Roll->LockOnDodgeRollMontages)
	{
		TestDodgeMontage(*this, LockOn.Value);
		if (LockOn.Value && Roll->DodgeMontage)
		{
			TestSameWindows(*this, *LockOn.Value, *Roll->DodgeMontage);
		}
	}

	const UBFDodgeAbility* Backstep = GetDefault<UBFDodgeAbility>(BackstepClass);
	TestDodgeMontage(*this, Backstep->DodgeMontage);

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
		TestTrue(FString::Printf(TEXT("%s cancels an attack"), *Name), CancelTags && CancelTags->HasTagExact(BFGameplayTags::Ability_Player_Attack));
		TestTrue(FString::Printf(TEXT("%s is held during an attack"), *Name), Ability->InputBufferBlockingTags.HasTagExact(BFGameplayTags::State_Attack));
		TestTrue(FString::Printf(TEXT("%s is held during a dodge"), *Name), Ability->InputBufferBlockingTags.HasTagExact(BFGameplayTags::State_Dodge));
		TestTrue(FString::Printf(TEXT("%s opens on the dodge cancel window"), *Name), Ability->InputCancelWindowTag.MatchesTagExact(BFGameplayTags::State_CancelWindow_Dodge));
		TestTrue(FString::Printf(TEXT("%s waits for its cancel window when pressed in the dodge input window"), *Name), Ability->InputWindowTag.MatchesTagExact(BFGameplayTags::State_InputWindow_Dodge));
	}
	return true;
}

bool FBFDodgeRestartTimingTest::RunTest(const FString& Parameters)
{
	using namespace BFDodgeTestData;

	const UAnimMontage* RollMontage = LoadDodgeMontage(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	if (!TestNotNull(TEXT("The Dodge Roll montage loads"), RollMontage))
	{
		return false;
	}
	const float DodgeCancelSeconds = FindWindow(*RollMontage, BFGameplayTags::State_CancelWindow_Dodge).Start;

	{
		constexpr float PressSeconds = 0.25f;
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.Begin(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		Fixture.AdvanceTo(PressSeconds);
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		TestEqual(TEXT("A roll pressed in the dodge input window does not restart at once"), Fixture.Activations.Num(), 1);
		Fixture.AdvanceUntilActivations(2, 2.0);
		if (TestEqual(TEXT("A roll pressed in the dodge input window restarts the roll"), Fixture.Activations.Num(), 2))
		{
			TestEqual(TEXT("It starts at the dodge cancel window"), Fixture.StartGap(), double(DodgeCancelSeconds), double(TimingTolerance));
		}
		TestEqual(TEXT("Stamina is spent once per roll"), Fixture.StaminaSpends, Fixture.Activations.Num());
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

	const UAnimMontage* RollMontage = LoadDodgeMontage(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	if (!TestNotNull(TEXT("The Dodge Roll montage loads"), RollMontage))
	{
		return false;
	}
	const double MinStartGap = FindWindow(*RollMontage, BFGameplayTags::State_CancelWindow_Dodge).Start - MashStartGapTolerance;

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
			TestTrue(FString::Printf(TEXT("Mashed roll %d starts %.4f s after the previous one, at least %.2f s"), Index + 1, Gap, MinStartGap), Gap >= MinStartGap);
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
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		TestEqual(TEXT("A roll in an open dodge cancel window restarts"), Fixture.Activations.Num(), 2);
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		Fixture.Tick();
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		Fixture.Tick();
		TestEqual(TEXT("Presses right after a restart do not restart again"), Fixture.Activations.Num(), 2);
		TestEqual(TEXT("Stamina is spent once per roll"), Fixture.StaminaSpends, 2);
	}
	return true;
}

bool FBFDodgeRestartIFramesTest::RunTest(const FString& Parameters)
{
	using namespace BFDodgeTestData;

	struct FDodge
	{
		FGameplayTag Input;
		FString AbilityClassName;
		const UAnimMontage* Montage = nullptr;
		double IFramesSeconds = 0.0;
	};
	FDodge Roll{ BFGameplayTags::InputTag_Dodge_DodgeRoll, TEXT("GA_Player_DodgeRoll_C") };
	FDodge Backstep{ BFGameplayTags::InputTag_Dodge_Backstep, TEXT("GA_Player_Backstep_C") };
	for (FDodge* Dodge : { &Roll, &Backstep })
	{
		const FString& Name = Dodge->AbilityClassName;
		Dodge->Montage = LoadDodgeMontage(Dodge->Input);
		FFixture Single;
		if (!TestNotNull(FString::Printf(TEXT("%s has a montage"), *Name), Dodge->Montage) || !Single.Spawn(*this))
		{
			return false;
		}
		Single.Begin(Dodge->Input);
		if (!TestEqual(FString::Printf(TEXT("%s: a single press starts"), *Name), Single.Activations.Num(), 1)
			|| !TestTrue(FString::Printf(TEXT("%s: a single press grants I-Frames in its frame"), *Name), Single.HasIFrames()))
		{
			return false;
		}
		Dodge->IFramesSeconds = Single.MeasureIFramesFrom(Single.Activations[0].Seconds);
		TestEqual(FString::Printf(TEXT("%s: the I-Frames last as long as their window"), *Name), Dodge->IFramesSeconds,
			double(FindWindow(*Dodge->Montage, BFGameplayTags::State_IFrames).End), double(IFramesToleranceSeconds));
	}

	for (const TPair<const FDodge*, const FDodge*>& Pair : { TPair<const FDodge*, const FDodge*>(&Roll, &Roll), TPair<const FDodge*, const FDodge*>(&Backstep, &Roll),
		TPair<const FDodge*, const FDodge*>(&Backstep, &Backstep), TPair<const FDodge*, const FDodge*>(&Roll, &Backstep) })
	{
		const FDodge& First = *Pair.Key;
		const FDodge& Second = *Pair.Value;
		const FString Name = FString::Printf(TEXT("%s to %s"), *First.AbilityClassName, *Second.AbilityClassName);
		FFixture Restart;
		if (!Restart.Spawn(*this))
		{
			return false;
		}
		Restart.Begin(First.Input);
		Restart.AdvanceTo(RestartPressSeconds);
		Restart.Press(Second.Input);
		Restart.AdvanceUntilActivations(2, 2.0);
		if (!TestEqual(FString::Printf(TEXT("%s: the buffered dodge starts"), *Name), Restart.Activations.Num(), 2))
		{
			continue;
		}
		TestEqual(FString::Printf(TEXT("%s: the second dodge is the pressed one"), *Name), Restart.Activations[1].Ability, Second.AbilityClassName);
		TestEqual(FString::Printf(TEXT("%s: it starts at the dodge cancel window"), *Name), Restart.StartGap(),
			double(FindWindow(*First.Montage, BFGameplayTags::State_CancelWindow_Dodge).Start), double(TimingTolerance));
		TestEqual(FString::Printf(TEXT("%s: one State.Dodge remains"), *Name), Restart.ASC->GetTagCount(BFGameplayTags::State_Dodge), 1);
		TestEqual(FString::Printf(TEXT("%s: Stamina is spent once per dodge"), *Name), Restart.StaminaSpends, 2);
		TestEqual(FString::Printf(TEXT("%s: restarted I-Frames match a single press"), *Name), Restart.MeasureIFramesFrom(Restart.Activations[1].Seconds),
			Second.IFramesSeconds, double(TickSeconds * 0.5f));
	}
	return true;
}

bool FBFDodgeRollAttackBufferTest::RunTest(const FString& Parameters)
{
	using namespace BFDodgeTestData;

	const UAnimMontage* RollMontage = LoadDodgeMontage(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	if (!TestNotNull(TEXT("The Dodge Roll montage loads"), RollMontage))
	{
		return false;
	}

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
			TestEqual(TEXT("It starts at the roll's attack cancel window"), Fixture.StartGap(), double(FindWindow(*RollMontage, BFGameplayTags::State_CancelWindow_Attack).Start), double(TimingTolerance));
		}
	}
	return true;
}

#endif
