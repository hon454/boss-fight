#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFFlaskAbility.h"
#include "AbilitySystem/BFFlaskRules.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Animation/AnimClassInterface.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNode_DeadBlending.h"
#include "Character/BFFlaskDefinition.h"
#include "Character/BFPlayerAnimInstance.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFPlayerMovementSettings.h"
#include "Combat/BFAttackDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayCueManager.h"
#include "GameplayEffect.h"
#include "Tests/BFTestAttackRules.h"
#include "Tests/BFTestHitSweepActor.h"
#include "Tests/BFTestMontageWindows.h"
#include "Tests/BFTestStaminaCheat.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskRulesTest, "BossFight.Flask.Rules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskDrinkTest, "BossFight.Flask.DrinkHealsAndSpendsACharge",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskHitInterruptTest, "BossFight.Flask.HitInterruptsBeforeHeal",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskBlockedTest, "BossFight.Flask.BlockedByActions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskChainTest, "BossFight.Flask.ChainDrink",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskChainMotionTest, "BossFight.Flask.ChainMotion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskPressInChainedDrinkTest, "BossFight.Flask.PressInAChainedDrinkAlwaysChains",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskHeldGuardTest, "BossFight.Flask.HeldGuardWaitsForTheChain",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskEarlyPressTest, "BossFight.Flask.PressBeforeInputWindowExpires",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskDrawAgainEmptyTest, "BossFight.Flask.NoDrawAgainAtZeroCharges",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskChainOpenBoundaryTest, "BossFight.Flask.PressAfterChainOpenDrawsAgain",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskChainLowFrameRateTest, "BossFight.Flask.ChainPressKeptAtLowFrameRate",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskWalkingMoveCancelTest, "BossFight.Flask.WalkingMoveCancelAtWeaponReveal",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskBlockingStatesTest, "BossFight.Flask.BlockedByStates",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFFlaskTestData
{
	using BFTestMontageWindows::FBFTestMontageWindow;
	using BFTestMontageWindows::FindWindow;
	using BFTestMontageWindows::ReadGrantTagWindows;

	const TCHAR* PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* DamageEffectClassPath = TEXT("/Game/_BossFight/Shared/GE_Damage.GE_Damage_C");

	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float FrameTolerance = TickSeconds + 0.001f;
	constexpr float WindowTolerance = 0.002f;
	constexpr float MaxCharges = 4.f;
	constexpr float LowHPScale = 0.3f;
	constexpr float BufferExpireSeconds = 0.5f;

	struct FActionTickFunction : public FTickFunction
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

		virtual FString DiagnosticMessage() override { return TEXT("BFFlaskTest action"); }
	};

	struct FHandSpeedLimits
	{
		// A hand that never moves passes every upper limit.
		float SlowestPeak = 0.f;
		float FastestPeak = 0.f;
		float ChangePerFrame = 0.f;
	};

	// Set these again when the clip of the chained drinks changes: each run writes the measured speeds to the log.
	// Without the Dead Blending node a press in the last frame before the chain changes the hand's speed by 410 cm/s in a frame.
	constexpr FHandSpeedLimits GulpLimits = { 40.f, 150.f, 40.f };
	constexpr FHandSpeedLimits LatePressLimits = { 40.f, 450.f, 200.f };
	constexpr FHandSpeedLimits LastGulpLeaveLimits = { 30.f, 180.f, 80.f };
	constexpr FHandSpeedLimits PressAfterLeaveLimits = { 40.f, 150.f, 45.f };

	// Montage positions of the drink, read from its notifies and windows.
	struct FTimes
	{
		float BottleShows = 0.f;
		float InputOpens = 0.f;
		float Rewind = 0.f;
		float Heal = 0.f;
		float AttackOpens = 0.f;
		float GuardOpens = 0.f;
		float ChainOpens = 0.f;
		float ChainMotionJoins = 0.f;
		float ChainMotionLeaves = 0.f;
		float WeaponShows = 0.f;
		float MoveOpens = 0.f;
	};

	struct FFixture
	{
		FBFScopedStaminaCostWaive CheatOff{0};
		FBFTestWorld World;
		ABFPlayerCharacter* Player = nullptr;
		UBFAbilitySystemComponent* ASC = nullptr;
		ABFTestHitSweepActor* Attacker = nullptr;
		UBFAttackDefinition* Attack = nullptr;
		double StartSeconds = 0.0;
		FActionTickFunction PostPhysicsTick;
		FDelegateHandle CueHandle;
		int32 HealCues = 0;
		float HPAtHealCue = 0.f;
		FVector HealCueOffset = FVector::ZeroVector;

		~FFixture()
		{
			if (CueHandle.IsValid())
			{
				UAbilitySystemGlobals::Get().GetGameplayCueManager()->OnGameplayCueRouted().Remove(CueHandle);
			}
			if (PostPhysicsTick.IsTickFunctionRegistered())
			{
				PostPhysicsTick.UnRegisterTickFunction();
			}
		}

		bool Spawn(FAutomationTestBase& Test)
		{
			UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerClassPath);
			UClass* DamageEffectClass = LoadClass<UGameplayEffect>(nullptr, DamageEffectClassPath);
			if (!Test.TestNotNull(TEXT("Player blueprint loads"), PlayerClass) || !Test.TestNotNull(TEXT("GE_Damage loads"), DamageEffectClass))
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
			Player->GetCharacterMovement()->GravityScale = 0.f;
			Player->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			ASC = Player->GetBFAbilitySystemComponent();
			CueHandle = UAbilitySystemGlobals::Get().GetGameplayCueManager()->OnGameplayCueRouted().AddLambda(
				[this](AActor* Target, FGameplayTag Tag, EGameplayCueEvent::Type Event, const FGameplayCueParameters& Parameters, EGameplayCueExecutionOptions)
				{
					if (Target == Player && Tag == BFGameplayTags::GameplayCue_Player_Flask_Heal && Event == EGameplayCueEvent::Executed)
					{
						++HealCues;
						HPAtHealCue = HP();
						HealCueOffset = Parameters.Location - Player->GetActorLocation();
					}
				});

			Attacker = World.Get()->SpawnActorDeferred<ABFTestHitSweepActor>(ABFTestHitSweepActor::StaticClass(), FTransform::Identity, nullptr, nullptr,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!Test.TestNotNull(TEXT("Test hit sweep actor spawns"), Attacker))
			{
				return false;
			}
			Attack = NewObject<UBFAttackDefinition>(Attacker);
			Attacker->AttackDefinition = Attack;
			Attacker->DamageEffect = DamageEffectClass;
			Attacker->AttackPower = BFTestAttackRules::AttackPower;
			Attacker->Radius = BFTestAttackRules::SweepRadius;
			Attacker->FinishSpawning(FTransform::Identity);

			PostPhysicsTick.bCanEverTick = true;
			PostPhysicsTick.TickGroup = TG_PostPhysics;
			PostPhysicsTick.RegisterTickFunction(World.Get()->PersistentLevel);

			Tick();
			StartSeconds = World.Get()->GetTimeSeconds();
			SetHP(MaxHP() * LowHPScale);
			return Test.TestEqual(TEXT("The player starts with full Flask charges"), Charges(), MaxCharges);
		}

		double Now() const { return World.Get()->GetTimeSeconds() - StartSeconds; }

		void Tick(float Seconds = TickSeconds)
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, Seconds);
		}

		void AdvanceFor(double Seconds)
		{
			const double End = Now() + Seconds;
			while (Now() + TickSeconds * 0.5 < End)
			{
				Tick();
			}
		}

		template<typename PredicateType>
		bool TickUntil(PredicateType Predicate, double MaxSeconds)
		{
			const double End = Now() + MaxSeconds;
			while (!Predicate() && Now() < End)
			{
				Tick();
			}
			return Predicate();
		}

		void Press(const FGameplayTag& InputTag) const
		{
			ASC->AbilityInputTagPressed(InputTag);
			ASC->AbilityInputTagReleased(InputTag);
		}

		void HitFromFront()
		{
			const FVector Direction(1.f, 0.f, 0.f);
			const FVector AttackerLocation = Player->GetActorLocation() + Direction * BFTestAttackRules::AttackerDistance;
			Attacker->SetActorLocation(AttackerLocation);
			Attacker->SweepStart = ABFTestHitSweepActor::GetChestPoint(*Player) - AttackerLocation;
			Attacker->SweepEnd = Attacker->SweepStart;
			PostPhysicsTick.Action = [this]() { Attacker->FireSweep(); };
			Tick();
		}

		float HP() const { return ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()); }
		float MaxHP() const { return ASC->GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()); }
		void SetHP(float Value) const { ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), Value); }
		float Charges() const { return ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetFlaskChargesAttribute()); }
		void SetCharges(float Value) const { ASC->SetNumericAttributeBase(UBFPlayerAttributeSet::GetFlaskChargesAttribute(), Value); }
		bool Has(const FGameplayTag& Tag) const { return ASC->HasMatchingGameplayTag(Tag); }
		bool WeaponVisible() const { return Player->GetWeaponMesh() && Player->GetWeaponMesh()->IsVisible(); }
		bool BottleVisible() const { return Player->GetFlaskMesh() && Player->GetFlaskMesh()->IsVisible(); }

		UBFFlaskAbility* FlaskInstance() const
		{
			for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
			{
				if (Spec.Ability && Spec.Ability->IsA<UBFFlaskAbility>())
				{
					return Cast<UBFFlaskAbility>(Spec.GetPrimaryInstance());
				}
			}
			return nullptr;
		}

		bool IsDrinking() const
		{
			const UBFFlaskAbility* Instance = FlaskInstance();
			return Instance && Instance->IsActive();
		}

		FTimes Times() const
		{
			const UBFFlaskAbility& Flask = *FlaskInstance();
			const UAnimMontage& Montage = *Flask.FlaskMontage;
			FTimes Times;
			Times.BottleShows = FindWindow(Montage, BFGameplayTags::State_FlaskVisible).Start;
			Times.InputOpens = FindWindow(Montage, BFGameplayTags::State_InputWindow_Flask).Start;
			Times.Rewind = Flask.FindChainRewindMontagePosition().Get(-1.f);
			Times.Heal = Flask.FindHealMontagePosition().Get(-1.f);
			Times.AttackOpens = FindWindow(Montage, BFGameplayTags::State_CancelWindow_Attack).Start;
			Times.GuardOpens = FindWindow(Montage, BFGameplayTags::State_CancelWindow_Guard).Start;
			Times.ChainOpens = Flask.FindChainOpenMontagePosition().Get(-1.f);
			Times.ChainMotionJoins = Flask.FindChainMotionJoinMontagePosition().Get(-1.f);
			Times.ChainMotionLeaves = Flask.FindChainMotionLeaveMontagePosition().Get(-1.f);
			Times.WeaponShows = FindWindow(Montage, BFGameplayTags::State_WeaponHidden).End;
			Times.MoveOpens = FindWindow(Montage, BFGameplayTags::State_CancelWindow_Move).Start;
			return Times;
		}

		bool IsNear(float At) const { return FlaskPosition() >= At - WindowTolerance && FlaskPosition() <= At + 2.f * FrameTolerance; }

		const UAnimMontage* FlaskMontage() const
		{
			for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
			{
				if (const UBFFlaskAbility* Flask = Cast<UBFFlaskAbility>(Spec.Ability))
				{
					return Flask->FlaskMontage;
				}
			}
			return nullptr;
		}

		// The Flask montage's weight after the frame. The engine leaves a montage at or below ZERO_ANIMWEIGHT_THRESH out of the
		// frame's pose (UAnimInstance::UpdateMontageEvaluationData), and then the UpperBody slot plays the base pose: the arm drops.
		bool FlaskMontageInPose() const
		{
			const UAnimInstance* AnimInstance = Player->GetMesh()->GetAnimInstance();
			const UAnimMontage* Montage = FlaskMontage();
			const FAnimMontageInstance* Instance = AnimInstance && Montage ? AnimInstance->GetActiveInstanceForMontage(Montage) : nullptr;
			return Instance && Instance->GetWeight() > ZERO_ANIMWEIGHT_THRESH;
		}

		float FlaskPosition() const
		{
			const UAnimInstance* AnimInstance = Player->GetMesh()->GetAnimInstance();
			const UAnimMontage* Montage = FlaskMontage();
			return AnimInstance && Montage && AnimInstance->Montage_IsActive(Montage) ? AnimInstance->Montage_GetPosition(Montage) : -1.f;
		}

		bool ShowsChainMotion() const
		{
			const UBFPlayerAnimInstance* AnimInstance = Cast<UBFPlayerAnimInstance>(Player->GetMesh()->GetAnimInstance());
			return AnimInstance && AnimInstance->bFlaskChaining;
		}

		FVector HandInBody() const { return Player->GetMesh()->GetSocketTransform(TEXT("hand_r"), RTS_Component).GetLocation(); }

		// The node keeps its state private: its debug line is the only way to read it.
		bool IsFlaskBlendRunning() const
		{
			UAnimInstance* AnimInstance = Player->GetMesh()->GetAnimInstance();
			for (const FStructProperty* Property : IAnimClassInterface::GetFromClass(AnimInstance->GetClass())->GetAnimNodeProperties())
			{
				if (Property->Struct == FAnimNode_DeadBlending::StaticStruct())
				{
					FNodeDebugData DebugData(AnimInstance);
					Property->ContainerPtrToValuePtr<FAnimNode_DeadBlending>(AnimInstance)->GatherDebugData(DebugData);
					const TArray<FNodeDebugData::FFlattenedDebugData> Lines = DebugData.GetFlattenedDebugData();
					return Lines.ContainsByPredicate([](const FNodeDebugData::FFlattenedDebugData& Line) { return Line.DebugLine.Contains(TEXT("DeadBlending")) && Line.DebugLine.Contains(TEXT("::Active")); });
				}
			}
			return false;
		}

		bool IsFlaskPressHeld() const
		{
			const TOptional<FBFBufferedInput>& Stored = ASC->GetBufferedInput();
			return Stored.IsSet() && Stored->InputTag == BFGameplayTags::InputTag_Flask;
		}

		bool Drink(FAutomationTestBase& Test)
		{
			Press(BFGameplayTags::InputTag_Flask);
			Tick();
			return Test.TestTrue(TEXT("The Flask starts"), IsDrinking());
		}
	};

	struct FHandSpeedMeter
	{
		FVector LastHand;
		TOptional<FVector> LastVelocity;
		float Fastest = 0.f;
		float LargestChange = 0.f;
		float LargestChangeAt = 0.f;
		FFixture& Fixture;

		explicit FHandSpeedMeter(FFixture& InFixture) : LastHand(InFixture.HandInBody()), Fixture(InFixture) {}

		template<typename PredicateType>
		void TickUntil(PredicateType Predicate, double MaxSeconds)
		{
			const double End = Fixture.Now() + MaxSeconds;
			while (!Predicate() && Fixture.Now() < End)
			{
				Fixture.Tick();
				Sample();
			}
		}

		void Sample()
		{
			const FVector Hand = Fixture.HandInBody();
			const FVector Velocity = (Hand - LastHand) / TickSeconds;
			Fastest = FMath::Max(Fastest, static_cast<float>(Velocity.Size()));
			const float Change = LastVelocity.IsSet() ? static_cast<float>((Velocity - *LastVelocity).Size()) : 0.f;
			if (Change > LargestChange)
			{
				LargestChange = Change;
				LargestChangeAt = Fixture.FlaskPosition();
			}
			LastHand = Hand;
			LastVelocity = Velocity;
		}

		void Check(FAutomationTestBase& Test, const FString& What, const FHandSpeedLimits& Limits) const
		{
			Test.AddInfo(FString::Printf(TEXT("%s: fastest hand %.0f cm/s, largest change in a frame %.0f cm/s at montage %.4f s"), *What, Fastest, LargestChange, LargestChangeAt));
			Test.TestTrue(FString::Printf(TEXT("%s: the hand moves, at %.0f cm/s or more (%.0f)"), *What, Limits.SlowestPeak, Fastest), Fastest >= Limits.SlowestPeak);
			Test.TestTrue(FString::Printf(TEXT("%s: the hand stays below %.0f cm/s (%.0f)"), *What, Limits.FastestPeak, Fastest), Fastest < Limits.FastestPeak);
			Test.TestTrue(FString::Printf(TEXT("%s: the hand's speed changes by less than %.0f cm/s in a frame (%.0f)"), *What, Limits.ChangePerFrame, LargestChange), LargestChange < Limits.ChangePerFrame);
		}
	};
}

bool FBFFlaskRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskRules;

	TestFalse(TEXT("0 charges is empty"), HasCharge(0.f));
	TestTrue(TEXT("1 charge can be drunk"), HasCharge(1.f));
	TestFalse(TEXT("A fraction below 1 is not a charge"), HasCharge(0.5f));

	TestEqual(TEXT("4 of 4 is a full Flask"), GetFill(4.f, 4.f), EBFFlaskFill::Full);
	TestEqual(TEXT("3 of 4 is a half Flask"), GetFill(3.f, 4.f), EBFFlaskFill::Half);
	TestEqual(TEXT("2 of 4 is a half Flask"), GetFill(2.f, 4.f), EBFFlaskFill::Half);
	TestEqual(TEXT("1 of 4 is a quarter Flask"), GetFill(1.f, 4.f), EBFFlaskFill::Quarter);
	TestEqual(TEXT("0 of 4 is an empty Flask"), GetFill(0.f, 4.f), EBFFlaskFill::Empty);
	TestEqual(TEXT("No maximum is an empty Flask"), GetFill(1.f, 0.f), EBFFlaskFill::Empty);

	FGameplayTagContainer Actions;
	Actions.AddTag(BFGameplayTags::State_Attack);
	Actions.AddTag(BFGameplayTags::State_Dodge);
	FGameplayTagContainer Owned;
	TestTrue(TEXT("The Flask starts when no action is running"), CanStartFlask(Owned, Actions, BFGameplayTags::State_CancelWindow_Flask));
	Owned.AddTag(BFGameplayTags::State_Attack);
	TestFalse(TEXT("The Flask does not start during an attack"), CanStartFlask(Owned, Actions, BFGameplayTags::State_CancelWindow_Flask));
	Owned.AddTag(BFGameplayTags::State_CancelWindow_Flask);
	TestTrue(TEXT("The Flask starts in the attack's Flask window"), CanStartFlask(Owned, Actions, BFGameplayTags::State_CancelWindow_Flask));
	TestFalse(TEXT("Without a window tag the action blocks the Flask"), CanStartFlask(Owned, Actions, FGameplayTag()));

	TestEqual(TEXT("A press held from before the chain opens chains the drink"), DecideFlaskPress(true, true, 3.f), EBFFlaskPress::ChainDrink);
	TestEqual(TEXT("A press made after the chain opens does not chain"), DecideFlaskPress(true, false, 3.f), EBFFlaskPress::Refuse);
	TestEqual(TEXT("A press after the bottle is put away draws it again"), DecideFlaskPress(false, false, 3.f), EBFFlaskPress::DrawAgain);
	TestEqual(TEXT("No chain without a charge"), DecideFlaskPress(true, true, 0.f), EBFFlaskPress::Refuse);
	TestEqual(TEXT("No new drink without a charge"), DecideFlaskPress(false, false, 0.f), EBFFlaskPress::Refuse);

	FGameplayTagContainer Drinking;
	Drinking.AddTag(BFGameplayTags::State_Recovering);

	TestTrue(TEXT("A press held after the heal waits for the next drink"), IsNextDrinkWaiting(true, true, 1.f));
	TestTrue(TEXT("Before the heal, a press waits when a charge is left after the running drink's own"), IsNextDrinkWaiting(true, false, 2.f));
	TestFalse(TEXT("Before the heal, the last charge is the running drink's own"), IsNextDrinkWaiting(true, false, 1.f));
	TestFalse(TEXT("No next drink without a charge"), IsNextDrinkWaiting(true, true, 0.f));
	TestFalse(TEXT("No next drink without a press"), IsNextDrinkWaiting(false, true, 3.f));

	const auto ShowsChainMotion = [](float Position, bool bChainedDrink, bool bNextDrinkWaits)
	{
		FBFFlaskChainMotionInput Input;
		Input.JoinPosition = 1.f;
		Input.LeavePosition = 1.4f;
		Input.ChainOpenPosition = 1.75f;
		Input.MontagePosition = Position;
		Input.bChainedDrink = bChainedDrink;
		Input.bNextDrinkWaits = bNextDrinkWaits;
		return ShouldShowChainMotion(Input);
	};
	TestFalse(TEXT("The first drink draws the bottle with the drink clip, also with a press held"), ShowsChainMotion(0.8f, false, true));
	TestTrue(TEXT("A held press joins the chain clip once the bottle is at the mouth"), ShowsChainMotion(1.f, false, true));
	TestTrue(TEXT("A press after the join joins at once"), ShowsChainMotion(1.7f, false, true));
	TestFalse(TEXT("A single drink never shows the chain clip"), ShowsChainMotion(1.2f, false, false));
	TestTrue(TEXT("A chained drink starts in the chain clip"), ShowsChainMotion(0.6f, true, false));
	TestTrue(TEXT("The last chained drink gulps in the chain clip"), ShowsChainMotion(1.39f, true, false));
	TestFalse(TEXT("The last chained drink puts the bottle away with the drink clip"), ShowsChainMotion(1.4f, true, false));
	TestTrue(TEXT("A chained drink with a press held stays in the chain clip"), ShowsChainMotion(1.7f, true, true));
	TestFalse(TEXT("Past the chain open no drink chains, so the drink clip puts the bottle away"), ShowsChainMotion(1.75f, true, true));

	TestTrue(TEXT("The first heal of a drink heals"), ShouldHeal(false, 2.f));
	TestFalse(TEXT("A drink heals once"), ShouldHeal(true, 2.f));
	TestFalse(TEXT("No heal without a charge"), ShouldHeal(false, 0.f));

	FGameplayTagContainer Idle;
	TestFalse(TEXT("No forced walk when idle"), ShouldForceWalk(Idle, BFGameplayTags::State_Guard, BFGameplayTags::State_Recovering));
	FGameplayTagContainer Guarding;
	Guarding.AddTag(BFGameplayTags::State_Guard);
	TestTrue(TEXT("The guard forces a walk"), ShouldForceWalk(Guarding, BFGameplayTags::State_Guard, BFGameplayTags::State_Recovering));
	TestTrue(TEXT("Drinking forces a walk"), ShouldForceWalk(Drinking, BFGameplayTags::State_Guard, BFGameplayTags::State_Recovering));
	return true;
}

bool FBFFlaskDrinkTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.Drink(*this))
	{
		return false;
	}
	const FTimes Times = Fixture.Times();
	const float StartHP = Fixture.HP();
	TestFalse(TEXT("The bottle has no collision"), Fixture.Player->GetFlaskMesh()->IsCollisionEnabled());
	TestTrue(TEXT("Drinking adds State.Recovering"), Fixture.Has(BFGameplayTags::State_Recovering));
	TestTrue(TEXT("Drinking hides the weapon"), Fixture.Has(BFGameplayTags::State_WeaponHidden));
	TestFalse(TEXT("The weapon mesh is hidden"), Fixture.WeaponVisible());
	TestFalse(TEXT("The hand is empty at the start of the drink"), Fixture.BottleVisible());
	TestEqual(TEXT("No charge is spent before the heal"), Fixture.Charges(), MaxCharges);
	const bool bBottleShown = Fixture.TickUntil([&]() { return Fixture.BottleVisible(); }, 1.0);
	TestTrue(TEXT("The Flask bottle shows during the draw"), bBottleShown);
	AddInfo(FString::Printf(TEXT("Bottle visible at montage %.4f s"), Fixture.FlaskPosition()));
	TestTrue(TEXT("The Flask bottle shows where the montage has it"), Fixture.IsNear(Times.BottleShows));

	int32 CuesBeforeHeal = 0;
	const bool bHealed = Fixture.TickUntil([&]()
	{
		const bool bSpent = Fixture.Charges() < MaxCharges;
		CuesBeforeHeal += bSpent ? 0 : Fixture.HealCues;
		return bSpent;
	}, 2.0);
	if (!TestTrue(TEXT("The heal lands"), bHealed))
	{
		return false;
	}
	TestEqual(TEXT("No heal cue plays before the heal"), CuesBeforeHeal, 0);
	TestEqual(TEXT("The heal cue plays in the frame of the heal"), Fixture.HealCues, 1);
	TestEqual(TEXT("The HP is restored when the heal cue plays"), Fixture.HPAtHealCue, Fixture.HP());
	const UBFFlaskDefinition* Definition = Fixture.Player->FlaskDefinition;
	if (!TestNotNull(TEXT("The player has a Flask definition"), Definition))
	{
		return false;
	}
	TestEqual(TEXT("The heal cue plays at the height the Flask definition sets"), Fixture.HealCueOffset, FVector(0.0, 0.0, Definition->HealCueHeight), 0.01f);
	AddInfo(FString::Printf(TEXT("Heal at montage %.4f s"), Fixture.FlaskPosition()));
	TestEqual(TEXT("The heal lands at its notify"), Fixture.FlaskPosition(), Times.Heal, FrameTolerance);
	TestEqual(TEXT("A drink spends one charge"), Fixture.Charges(), MaxCharges - 1.f);
	float HealAmount = 0.f;
	const UGameplayEffect* Heal = Fixture.FlaskInstance()->HealEffect->GetDefaultObject<UGameplayEffect>();
	FGameplayEffectSpec HealSpec(Heal, Fixture.ASC->MakeEffectContext(), 1.f);
	HealSpec.CaptureAttributeDataFromTarget(Fixture.ASC);
	TestTrue(TEXT("The heal effect gives an amount"), Heal->Modifiers[0].ModifierMagnitude.AttemptCalculateMagnitude(HealSpec, HealAmount) && HealAmount > 0.f);
	TestEqual(TEXT("A drink heals what its effect says"), Fixture.HP() - StartHP, HealAmount, 0.01f);

	const bool bShown = Fixture.TickUntil([&]() { return Fixture.WeaponVisible(); }, 2.0);
	TestTrue(TEXT("The weapon shows again"), bShown);
	AddInfo(FString::Printf(TEXT("Weapon visible at montage %.4f s"), Fixture.FlaskPosition()));
	TestTrue(TEXT("The weapon shows where the montage has it"), Fixture.IsNear(Times.WeaponShows));
	TestFalse(TEXT("The Flask bottle goes on the frame the weapon shows"), Fixture.BottleVisible());
	TestTrue(TEXT("The drink ends"), Fixture.TickUntil([&]() { return !Fixture.IsDrinking(); }, 2.0));
	TestFalse(TEXT("State.Recovering is removed"), Fixture.Has(BFGameplayTags::State_Recovering));
	TestEqual(TEXT("The drink healed once"), Fixture.Charges(), MaxCharges - 1.f);
	TestEqual(TEXT("The heal cue plays once"), Fixture.HealCues, 1);

	Fixture.SetHP(Fixture.MaxHP());
	if (!Fixture.Drink(*this))
	{
		return false;
	}
	Fixture.TickUntil([&]() { return !Fixture.IsDrinking(); }, 4.0);
	TestEqual(TEXT("The heal cue also plays with full HP"), Fixture.HealCues, 2);
	return true;
}

bool FBFFlaskHitInterruptTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	struct FCase
	{
		const TCHAR* Name;
		FGameplayTag Input; // None: a hit
		FGameplayTag State;
		bool bAfterHeal;
	};
	const FCase Cases[] = {
		{ TEXT("A hit"), FGameplayTag(), BFGameplayTags::State_HitReact, false },
		{ TEXT("A roll"), BFGameplayTags::InputTag_Dodge_DodgeRoll, BFGameplayTags::State_Dodge, false },
		{ TEXT("An attack while walking, before the move cancel"), BFGameplayTags::InputTag_Attack_Light, BFGameplayTags::State_Attack, true },
	};
	for (const FCase& Case : Cases)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this) || !Fixture.Drink(*this))
		{
			return false;
		}
		const auto What = [&Case](const TCHAR* Text) { return FString::Printf(TEXT("%s: %s"), Case.Name, Text); };
		if (Case.bAfterHeal)
		{
			Fixture.Player->ApplyMoveInput(FVector2D(0.f, 1.f));
			const FTimes Times = Fixture.Times();
			Fixture.TickUntil([&]() { return Fixture.FlaskPosition() >= Times.AttackOpens; }, 2.0);
			TestTrue(What(TEXT("the attack opens before the chain")), Fixture.FlaskPosition() < Times.ChainOpens);
		}
		else
		{
			Fixture.AdvanceFor(0.5);
		}
		TestTrue(What(TEXT("the drink is still running before it")), Fixture.IsDrinking());
		const float HPBefore = Fixture.HP();
		if (Case.Input.IsValid())
		{
			Fixture.Press(Case.Input);
			Fixture.Tick();
		}
		else
		{
			Fixture.HitFromFront();
			Fixture.Tick();
			TestTrue(What(TEXT("it deals damage")), Fixture.HP() < HPBefore);
			Fixture.Press(BFGameplayTags::InputTag_Flask);
			Fixture.Tick();
		}
		TestTrue(What(TEXT("it starts")), Fixture.Has(Case.State));
		TestFalse(What(TEXT("it ends the drink")), Fixture.IsDrinking());
		TestFalse(What(TEXT("State.Recovering is removed")), Fixture.Has(BFGameplayTags::State_Recovering));
		TestTrue(What(TEXT("the weapon shows at once")), Fixture.WeaponVisible());
		TestFalse(What(TEXT("the bottle goes at once")), Fixture.BottleVisible());
		const float HPAfter = Fixture.HP();
		Fixture.AdvanceFor(1.5);
		TestEqual(What(TEXT("no heal follows")), Fixture.HP(), HPAfter);
		TestEqual(What(TEXT("the charges")), Fixture.Charges(), Case.bAfterHeal ? MaxCharges - 1.f : MaxCharges);
		TestEqual(What(TEXT("the heal cue plays only for a heal")), Fixture.HealCues, Case.bAfterHeal ? 1 : 0);
	}
	return true;
}

bool FBFFlaskBlockedTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	Fixture.Press(BFGameplayTags::InputTag_Attack_Light);
	Fixture.Tick();
	if (!TestTrue(TEXT("The attack starts"), Fixture.Has(BFGameplayTags::State_Attack)))
	{
		return false;
	}
	Fixture.Press(BFGameplayTags::InputTag_Flask);
	Fixture.Tick();
	TestFalse(TEXT("The Flask does not start during the attack"), Fixture.IsDrinking());
	const bool bWindow = Fixture.TickUntil([&]() { return Fixture.Has(BFGameplayTags::State_CancelWindow_Flask); }, 2.0);
	if (!TestTrue(TEXT("The attack opens its Flask window"), bWindow))
	{
		return false;
	}
	Fixture.Press(BFGameplayTags::InputTag_Flask);
	Fixture.Tick();
	TestTrue(TEXT("The Flask starts in the attack's Flask window"), Fixture.IsDrinking());
	Fixture.TickUntil([&]() { return !Fixture.IsDrinking(); }, 4.0);

	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Guard);
	Fixture.Tick();
	if (!TestTrue(TEXT("The guard is raised"), Fixture.Has(BFGameplayTags::State_Guard)))
	{
		return false;
	}
	Fixture.Press(BFGameplayTags::InputTag_Flask);
	Fixture.Tick();
	Fixture.Tick();
	TestTrue(TEXT("The Flask starts during the guard"), Fixture.IsDrinking());
	TestFalse(TEXT("The guard ends for the drink"), Fixture.Has(BFGameplayTags::State_Guard));
	Fixture.ASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Guard);
	return true;
}

bool FBFFlaskChainTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.Drink(*this))
	{
		return false;
	}
	const FTimes Times = Fixture.Times();
	Fixture.TickUntil([&]() { return Fixture.Charges() < MaxCharges; }, 2.0);
	const double FirstHealSeconds = Fixture.Now();
	Fixture.TickUntil([&]() { return Fixture.FlaskPosition() >= Times.Heal + 0.2f; }, 2.0);
	Fixture.Press(BFGameplayTags::InputTag_Flask);
	Fixture.Tick();
	TestTrue(TEXT("A press in the Flask input window is held until the Flask cancel window"), Fixture.IsFlaskPressHeld() && Fixture.ASC->GetBufferedInput()->WaitsForCancelWindow());
	TestEqual(TEXT("The held chain spends nothing yet"), Fixture.Charges(), MaxCharges - 1.f);

	int32 BottleHiddenTicks = 0;
	int32 OutOfPoseTicks = 0;
	float RewoundTo = -1.f;
	float LastPosition = 0.f;
	const bool bChained = Fixture.TickUntil([&]()
	{
		BottleHiddenTicks += Fixture.BottleVisible() ? 0 : 1;
		OutOfPoseTicks += Fixture.FlaskMontageInPose() ? 0 : 1;
		const float P = Fixture.FlaskPosition();
		if (RewoundTo < 0.f && P < LastPosition)
		{
			RewoundTo = P;
			AddInfo(FString::Printf(TEXT("Chain rewind from montage %.4f s to %.4f s"), LastPosition, P));
			// LastPosition is the position before the frame that passes the notify: the chain runs inside that frame, at the notify.
			TestTrue(TEXT("The chain runs in the frame that passes the chain open notify"), LastPosition < Times.ChainOpens && LastPosition + FrameTolerance >= Times.ChainOpens);
			TestEqual(TEXT("The chain keeps the montage clock: it goes back from where the old play would be"), P, LastPosition + TickSeconds - (Times.ChainOpens - Times.Rewind), WindowTolerance);
		}
		LastPosition = P;
		return Fixture.Charges() < MaxCharges - 1.f;
	}, 1.5);
	TestEqual(TEXT("The Flask bottle stays in the hand through the chain"), BottleHiddenTicks, 0);
	TestEqual(TEXT("The Flask montage stays in the pose in every frame of the chain (the upper body does not drop)"), OutOfPoseTicks, 0);
	if (!TestTrue(TEXT("The chain heals"), bChained))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("Chain heal at %.4f s, montage %.4f s, %.4f s after the first heal"), Fixture.Now(), Fixture.FlaskPosition(), Fixture.Now() - FirstHealSeconds));
	TestTrue(TEXT("The chain goes back to the rewind notify"), RewoundTo >= Times.Rewind && RewoundTo <= Times.Rewind + 2.f * FrameTolerance);
	TestEqual(TEXT("The chain heals at the heal notify"), Fixture.FlaskPosition(), Times.Heal, FrameTolerance);
	TestTrue(TEXT("The chain heals one loop after the first heal (within a frame)"), FMath::Abs(Fixture.Now() - FirstHealSeconds - (Times.ChainOpens - Times.Rewind)) <= FrameTolerance);
	TestTrue(TEXT("The drink is still running"), Fixture.IsDrinking());
	TestFalse(TEXT("The weapon stays hidden through the chain"), Fixture.WeaponVisible());
	TestEqual(TEXT("Two drinks spend two charges"), Fixture.Charges(), MaxCharges - 2.f);
	TestEqual(TEXT("Each chained drink plays the heal cue"), Fixture.HealCues, 2);
	Fixture.TickUntil([&]() { return !Fixture.IsDrinking(); }, 3.0);
	TestEqual(TEXT("No more heals without a press"), Fixture.Charges(), MaxCharges - 2.f);

	// The last charge: a press held before the heal and a press after it must not rewind the drink.
	for (const float PressAt : { Times.InputOpens + 0.05f, Times.Heal + 0.2f })
	{
		Fixture.SetCharges(1.f);
		if (!Fixture.Drink(*this))
		{
			return false;
		}
		const UBFFlaskAbility* Instance = Fixture.FlaskInstance();
		Fixture.TickUntil([&]() { return Fixture.FlaskPosition() >= PressAt; }, 2.0);
		Fixture.Press(BFGameplayTags::InputTag_Flask);
		Fixture.Tick();
		float HPAfterHeal = Fixture.Charges() < 1.f ? Fixture.HP() : -1.f;
		float Last = 0.f;
		bool bRewound = false;
		float HPAtEnd = Fixture.HP();
		Fixture.TickUntil([&]()
		{
			const float P = Fixture.FlaskPosition();
			bRewound |= P >= 0.f && P < Last;
			Last = P >= 0.f ? P : Last;
			if (HPAfterHeal < 0.f && Fixture.Charges() < 1.f)
			{
				HPAfterHeal = Fixture.HP();
			}
			HPAtEnd = Fixture.HP();
			return !Fixture.IsDrinking();
		}, 3.0);
		AddInfo(FString::Printf(TEXT("Press at %.2f s with the last charge: last montage position %.4f s, drinks %d"), PressAt, Last, Instance ? Instance->GetDrinkCount() : -1));
		TestFalse(FString::Printf(TEXT("Press at %.2f s: no rewind without a charge"), PressAt), bRewound);
		TestEqual(FString::Printf(TEXT("Press at %.2f s: one drink without a charge"), PressAt), Instance ? Instance->GetDrinkCount() : -1, 1);
		TestEqual(FString::Printf(TEXT("Press at %.2f s: the last charge is spent once"), PressAt), Fixture.Charges(), 0.f);
		TestTrue(FString::Printf(TEXT("Press at %.2f s: the drink plays to its end"), PressAt), Last >= Times.WeaponShows);
		TestEqual(FString::Printf(TEXT("Press at %.2f s: no heal after the last charge"), PressAt), HPAtEnd, HPAfterHeal);
	}
	return true;
}

bool FBFFlaskChainMotionTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this) || !Fixture.Drink(*this))
		{
			return false;
		}
		const FTimes Times = Fixture.Times();
		if (!TestTrue(TEXT("The montage has its times in order"), Times.Rewind < Times.ChainMotionJoins && Times.ChainMotionJoins <= Times.ChainMotionLeaves && Times.ChainMotionLeaves < Times.ChainOpens))
		{
			return false;
		}
		bool bShown = false;
		Fixture.TickUntil([&]() { bShown |= Fixture.ShowsChainMotion(); return !Fixture.IsDrinking(); }, 4.0);
		TestFalse(TEXT("A single drink never shows the chain motion"), bShown);
	}

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.Drink(*this))
	{
		return false;
	}
	const FTimes Times = Fixture.Times();
	const UBFFlaskAbility* Flask = Fixture.FlaskInstance();
	Fixture.TickUntil([&]() { return Fixture.FlaskPosition() >= Times.InputOpens + 0.05f; }, 2.0);
	Fixture.Press(BFGameplayTags::InputTag_Flask);
	Fixture.TickUntil([&]() { return Fixture.FlaskPosition() >= Times.ChainMotionJoins - 2.f * TickSeconds; }, 2.0);
	TestFalse(TEXT("The first drink brings the bottle to the mouth with the drink clip"), Fixture.ShowsChainMotion());
	FHandSpeedMeter Gulps(Fixture);

	int32 LastDrink = 1;
	int32 DropFrames = 0;
	Gulps.TickUntil([&]() { return Fixture.FlaskPosition() >= Times.ChainMotionJoins + TickSeconds; }, 2.0);
	Gulps.TickUntil([&]()
	{
		if (Flask->GetDrinkCount() > LastDrink)
		{
			LastDrink = Flask->GetDrinkCount();
			if (LastDrink < static_cast<int32>(MaxCharges))
			{
				Fixture.Press(BFGameplayTags::InputTag_Flask);
			}
		}
		DropFrames += Fixture.ShowsChainMotion() ? 0 : 1;
		return LastDrink == static_cast<int32>(MaxCharges) && Fixture.FlaskPosition() + 2.f * TickSeconds >= Times.ChainMotionLeaves;
	}, 8.0);
	TestEqual(TEXT("Every charge was drunk in one chain"), LastDrink, static_cast<int32>(MaxCharges));
	TestEqual(TEXT("The chain motion shows in every frame from the first gulp to the last"), DropFrames, 0);
	Gulps.Check(*this, TEXT("Chained drinks"), GulpLimits);

	FHandSpeedMeter LastGulpLeaves(Fixture);
	LastGulpLeaves.TickUntil([&]() { return Fixture.FlaskPosition() >= Times.AttackOpens; }, 1.0);
	TestFalse(TEXT("The last chained drink puts the bottle away with the drink clip"), Fixture.ShowsChainMotion());
	LastGulpLeaves.Check(*this, TEXT("After the last gulp"), LastGulpLeaveLimits);

	for (const float PressAt : { Times.AttackOpens, (Times.AttackOpens + Times.ChainOpens) * 0.5f, Times.ChainOpens - TickSeconds })
	{
		FFixture Late;
		if (!Late.Spawn(*this) || !Late.Drink(*this))
		{
			return false;
		}
		Late.TickUntil([&]() { return Late.FlaskPosition() >= PressAt - 2.f * TickSeconds; }, 3.0);
		FHandSpeedMeter Meter(Late);
		Meter.TickUntil([&]() { return Late.FlaskPosition() >= PressAt - 0.5f * TickSeconds; }, 1.0);
		const FString What = FString::Printf(TEXT("Late press at %.4f s"), Late.FlaskPosition());
		Late.Press(BFGameplayTags::InputTag_Flask);
		bool bBlendRan = false;
		Meter.TickUntil([&]()
		{
			bBlendRan |= Late.IsFlaskBlendRunning();
			return Late.FlaskInstance()->GetDrinkCount() == 2 && Late.FlaskPosition() >= Times.ChainMotionJoins;
		}, 2.0);
		TestEqual(What + TEXT(": the press chains"), Late.FlaskInstance()->GetDrinkCount(), 2);
		TestTrue(What + TEXT(": the Flask blend runs"), bBlendRan);
		Meter.Check(*this, What, LatePressLimits);
	}

	// A press made once the heal is seen comes after a chained drink went back to the drink clip, and calls the chain clip again.
	for (const float AfterLeave : { 0.05f, 0.1f, 0.2f, 0.35f })
	{
		FFixture Again;
		if (!Again.Spawn(*this) || !Again.Drink(*this))
		{
			return false;
		}
		Again.TickUntil([&]() { return Again.FlaskPosition() >= Times.InputOpens + 0.05f; }, 2.0);
		Again.Press(BFGameplayTags::InputTag_Flask);
		Again.TickUntil([&]() { return Again.FlaskInstance()->GetDrinkCount() == 2 && Again.FlaskPosition() >= Times.ChainMotionLeaves - 2.f * TickSeconds; }, 3.0);
		const FString What = FString::Printf(TEXT("Press %.2f s after the chained drinks leave"), AfterLeave);
		FHandSpeedMeter Meter(Again);
		for (const int32 Drink : { 2, 3 })
		{
			Meter.TickUntil([&]() { return Again.FlaskInstance()->GetDrinkCount() == Drink && Again.FlaskPosition() >= Times.ChainMotionLeaves + AfterLeave - 0.5f * TickSeconds; }, 2.0);
			TestFalse(What + TEXT(": the drink clip shows before the press"), Again.ShowsChainMotion());
			Again.Press(BFGameplayTags::InputTag_Flask);
			Meter.TickUntil([&]() { return Again.ShowsChainMotion(); }, 2.f * TickSeconds);
			TestTrue(What + TEXT(": the chain motion shows again"), Again.ShowsChainMotion());
		}
		Meter.TickUntil([&]() { return Again.FlaskInstance()->GetDrinkCount() == 4 && Again.FlaskPosition() >= Times.Heal; }, 2.0);
		TestEqual(What + TEXT(": every press chains"), Again.FlaskInstance()->GetDrinkCount(), 4);
		Meter.Check(*this, What, PressAfterLeaveLimits);
	}

	FFixture Guard;
	if (!Guard.Spawn(*this))
	{
		return false;
	}
	int32 FramesInFlaskBlend = 0;
	for (int32 Transition = 0; Transition < 4; ++Transition)
	{
		if (Transition % 2 == 0)
		{
			Guard.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Guard);
		}
		else
		{
			Guard.ASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Guard);
		}
		for (int32 Frame = 0; Frame < 30; ++Frame)
		{
			Guard.Tick();
			FramesInFlaskBlend += Guard.IsFlaskBlendRunning() ? 1 : 0;
		}
		TestEqual(TEXT("The guard goes up and down"), Guard.Has(BFGameplayTags::State_Guard), Transition % 2 == 0);
	}
	TestEqual(TEXT("The guard's transitions do not go through the Flask blend"), FramesInFlaskBlend, 0);

	FFixture Cancelled;
	if (!Cancelled.Spawn(*this) || !Cancelled.Drink(*this))
	{
		return false;
	}
	Cancelled.TickUntil([&]() { return Cancelled.FlaskPosition() >= Times.Heal + 0.1f; }, 2.0);
	Cancelled.Press(BFGameplayTags::InputTag_Flask);
	Cancelled.TickUntil([&]() { return Cancelled.FlaskInstance()->GetDrinkCount() == 2 && Cancelled.FlaskPosition() >= Times.Rewind + 0.1f; }, 2.0);
	TestTrue(TEXT("The chained drink shows the chain motion"), Cancelled.ShowsChainMotion());
	Cancelled.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	Cancelled.Tick();
	TestFalse(TEXT("The roll ends the drink"), Cancelled.IsDrinking());
	TestTrue(TEXT("The cancelled drink blends out from the chain motion"), Cancelled.ShowsChainMotion());
	Cancelled.AdvanceFor(1.0);
	TestFalse(TEXT("The chain motion ends with the blend out"), Cancelled.ShowsChainMotion());
	return true;
}

bool FBFFlaskPressInChainedDrinkTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	// One press at any time of a chained drink gives one more drink: no press is lost and none heals twice.
	enum class EPress : uint8
	{
		FrameOfTheChain,
		BeforeHeal,
		FrameOfTheHeal,
		LastFrameBeforeChain
	};
	struct FCase
	{
		const TCHAR* Name;
		EPress Press;
		float StepSeconds;
	};
	const FCase Cases[] = {
		{ TEXT("In the frame of the chain"), EPress::FrameOfTheChain, TickSeconds },
		{ TEXT("In the frame of the chain at 10 fps"), EPress::FrameOfTheChain, 0.1f },
		{ TEXT("Before the heal"), EPress::BeforeHeal, TickSeconds },
		{ TEXT("In the frame of the heal"), EPress::FrameOfTheHeal, TickSeconds },
		{ TEXT("In the last frame before the chain"), EPress::LastFrameBeforeChain, TickSeconds },
	};
	for (const FCase& Case : Cases)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this) || !Fixture.Drink(*this))
		{
			return false;
		}
		const FTimes Times = Fixture.Times();
		const float LowHP = Fixture.HP();
		TArray<double> HealSeconds;
		int32 FlickerFrames = 0;
		const auto Step = [&]()
		{
			Fixture.Tick(Case.StepSeconds);
			if (Fixture.HP() > LowHP)
			{
				HealSeconds.Add(Fixture.Now());
				Fixture.SetHP(LowHP);
			}
			const float Position = Fixture.FlaskPosition();
			if (Position > Times.BottleShows + 2.f * Case.StepSeconds && Position < Times.WeaponShows - Case.StepSeconds)
			{
				FlickerFrames += Fixture.WeaponVisible() || !Fixture.BottleVisible() ? 1 : 0;
			}
		};
		const auto StepUntil = [&](TFunctionRef<bool()> Predicate, double MaxSeconds)
		{
			const double End = Fixture.Now() + MaxSeconds;
			while (!Predicate() && Fixture.Now() < End)
			{
				Step();
			}
			return Predicate();
		};

		StepUntil([&]() { return Fixture.FlaskPosition() >= Times.Heal + 0.2f; }, 2.0);
		Fixture.Press(BFGameplayTags::InputTag_Flask);
		const UBFFlaskAbility* Flask = Fixture.FlaskInstance();
		if (!TestTrue(FString::Printf(TEXT("%s: the first press chains"), Case.Name), StepUntil([&]() { return Flask->GetDrinkCount() == 2; }, 2.0)))
		{
			continue;
		}
		switch (Case.Press)
		{
		case EPress::FrameOfTheChain:
			break;
		case EPress::BeforeHeal:
			StepUntil([&]() { return Fixture.FlaskPosition() >= (Times.Rewind + Times.Heal) * 0.5f; }, 2.0);
			break;
		case EPress::FrameOfTheHeal:
			StepUntil([&]() { return HealSeconds.Num() == 2; }, 2.0);
			break;
		case EPress::LastFrameBeforeChain:
			StepUntil([&]() { return Fixture.FlaskPosition() + Case.StepSeconds >= Times.ChainOpens; }, 2.0);
			break;
		}
		AddInfo(FString::Printf(TEXT("%s: pressed at montage %.4f s"), Case.Name, Fixture.FlaskPosition()));
		Fixture.Press(BFGameplayTags::InputTag_Flask);
		StepUntil([&]() { return !Fixture.IsDrinking(); }, 5.0);

		TestEqual(FString::Printf(TEXT("%s: the press gives one more heal"), Case.Name), HealSeconds.Num(), 3);
		TestEqual(FString::Printf(TEXT("%s: each heal spends one charge"), Case.Name), Fixture.Charges(), MaxCharges - 3.f);
		for (int32 Index = 1; Index < HealSeconds.Num(); ++Index)
		{
			TestEqual(FString::Printf(TEXT("%s: heal %d comes one loop after the last"), Case.Name, Index + 1), static_cast<float>(HealSeconds[Index] - HealSeconds[Index - 1]),
				Times.ChainOpens - Times.Rewind, Case.StepSeconds + 0.001f);
		}
		TestEqual(FString::Printf(TEXT("%s: the bottle stays shown and the sword hidden through the chains"), Case.Name), FlickerFrames, 0);
	}
	return true;
}

bool FBFFlaskHeldGuardTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	// The guard window opens before the chain does. A guard held from before a queued press waits for its chain, and only for that.
	// A guard pressed after the queued press wins: it ends the drink and the press is gone.
	enum class EFlaskPress : uint8
	{
		None,
		BeforeHeal,
		AfterHeal,
		AfterChainOpens
	};
	enum class EGuardPress : uint8
	{
		BeforeDrink,
		BeforeItsWindow,
		InItsWindow
	};
	struct FCase
	{
		const TCHAR* Name;
		float Charges;
		EGuardPress GuardPress;
		EFlaskPress FlaskPress;
		int32 Heals;
	};
	const FCase Cases[] = {
		{ TEXT("Held guard and a press after the heal"), MaxCharges, EGuardPress::BeforeDrink, EFlaskPress::AfterHeal, 2 },
		{ TEXT("Held guard and no press"), MaxCharges, EGuardPress::BeforeDrink, EFlaskPress::None, 1 },
		{ TEXT("Held guard and a press before the last charge is spent"), 1.f, EGuardPress::BeforeDrink, EFlaskPress::BeforeHeal, 1 },
		{ TEXT("Held guard and a press after the last charge is spent"), 1.f, EGuardPress::BeforeDrink, EFlaskPress::AfterHeal, 1 },
		{ TEXT("Guard pressed while a chain is queued"), MaxCharges, EGuardPress::InItsWindow, EFlaskPress::AfterHeal, 1 },
		{ TEXT("Guard pressed after the queued press, before its window"), MaxCharges, EGuardPress::BeforeItsWindow, EFlaskPress::AfterHeal, 1 },
		{ TEXT("Guard pressed while a new drink is queued"), MaxCharges, EGuardPress::InItsWindow, EFlaskPress::AfterChainOpens, 1 },
	};
	for (const FCase& Case : Cases)
	{
		const auto What = [&Case](const TCHAR* Text) { return FString::Printf(TEXT("%s: %s"), Case.Name, Text); };
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.SetCharges(Case.Charges);
		if (Case.GuardPress == EGuardPress::BeforeDrink)
		{
			Fixture.Player->InputTagPressed(BFGameplayTags::InputTag_Guard);
			Fixture.Tick();
			TestTrue(What(TEXT("the guard is up before the drink")), Fixture.Has(BFGameplayTags::State_Guard));
		}
		if (!Fixture.Drink(*this))
		{
			return false;
		}
		const FTimes Times = Fixture.Times();
		if (!TestTrue(What(TEXT("the guard window opens before the chain")), Times.GuardOpens + FrameTolerance < Times.ChainOpens))
		{
			return false;
		}
		const float LowHP = Fixture.HP();
		int32 Heals = 0;
		int32 FlickerFrames = 0;
		float LastPosition = 0.f;
		const auto StepUntil = [&](TFunctionRef<bool()> Predicate)
		{
			return Fixture.TickUntil([&]()
			{
				if (Predicate())
				{
					return true;
				}
				if (Fixture.HP() > LowHP)
				{
					++Heals;
					Fixture.SetHP(LowHP);
				}
				const float Position = Fixture.FlaskPosition();
				if (Fixture.IsDrinking() && Position > Times.BottleShows + FrameTolerance && Position < Times.WeaponShows - FrameTolerance)
				{
					FlickerFrames += Fixture.WeaponVisible() || !Fixture.BottleVisible() ? 1 : 0;
				}
				LastPosition = Position >= 0.f ? Position : LastPosition;
				return false;
			}, 5.0);
		};

		if (Case.FlaskPress == EFlaskPress::BeforeHeal)
		{
			StepUntil([&]() { return Fixture.FlaskPosition() >= (Times.InputOpens + Times.Heal) * 0.5f; });
			Fixture.Press(BFGameplayTags::InputTag_Flask);
			TestTrue(What(TEXT("the press is held")), Fixture.IsFlaskPressHeld());
		}
		if (Case.FlaskPress == EFlaskPress::AfterHeal)
		{
			StepUntil([&]() { return Fixture.FlaskPosition() >= Times.Heal + 0.2f; });
			Fixture.Press(BFGameplayTags::InputTag_Flask);
			TestEqual(What(TEXT("the press is held only with a charge left")), Fixture.IsFlaskPressHeld(), Fixture.Charges() >= 1.f);
		}
		if (Case.FlaskPress == EFlaskPress::AfterChainOpens)
		{
			StepUntil([&]() { return Fixture.FlaskPosition() >= (Times.ChainOpens + Times.WeaponShows) * 0.5f; });
			Fixture.Press(BFGameplayTags::InputTag_Flask);
			TestTrue(What(TEXT("the press is held")), Fixture.IsFlaskPressHeld());
		}
		float GuardComesUpAt = Times.GuardOpens;
		if (Case.GuardPress == EGuardPress::BeforeItsWindow)
		{
			StepUntil([&]() { return Fixture.FlaskPosition() >= Times.GuardOpens - 0.1f; });
			Fixture.Player->InputTagPressed(BFGameplayTags::InputTag_Guard);
			TestFalse(What(TEXT("the guard waits for its window")), Fixture.Has(BFGameplayTags::State_Guard));
		}
		if (Case.GuardPress == EGuardPress::InItsWindow)
		{
			StepUntil([&]() { return Fixture.FlaskPosition() >= Times.GuardOpens + FrameTolerance; });
			GuardComesUpAt = Fixture.FlaskPosition();
			Fixture.Player->InputTagPressed(BFGameplayTags::InputTag_Guard);
			TestTrue(What(TEXT("the guard comes up at once")), Fixture.Has(BFGameplayTags::State_Guard));
		}
		TestTrue(What(TEXT("the guard comes up")), StepUntil([&]() { return Fixture.Has(BFGameplayTags::State_Guard); }));
		TestFalse(What(TEXT("the guard ends the drink")), Fixture.IsDrinking());
		TestEqual(What(TEXT("the heals")), Heals, Case.Heals);
		TestEqual(What(TEXT("the charges")), Fixture.Charges(), Case.Charges - Case.Heals);
		TestEqual(What(TEXT("the bottle stays shown and the sword hidden through the drinks")), FlickerFrames, 0);
		AddInfo(FString::Printf(TEXT("%s: the guard came up after montage %.4f s"), Case.Name, LastPosition));
		TestEqual(What(TEXT("the guard comes up where its window opens or where it is pressed in it")), LastPosition, GuardComesUpAt, 2.f * FrameTolerance);

		int32 FramesWithoutGuard = 0;
		int32 DrinkingFrames = 0;
		const double HoldUntil = Fixture.Now() + Times.WeaponShows;
		while (Fixture.Now() < HoldUntil)
		{
			Fixture.Tick();
			FramesWithoutGuard += Fixture.Has(BFGameplayTags::State_Guard) ? 0 : 1;
			DrinkingFrames += Fixture.IsDrinking() ? 1 : 0;
		}
		TestEqual(What(TEXT("frames without the guard after it came up")), FramesWithoutGuard, 0);
		TestEqual(What(TEXT("frames of drinking after the guard came up")), DrinkingFrames, 0);
		TestEqual(What(TEXT("the charges after the guard was held")), Fixture.Charges(), Case.Charges - Case.Heals);
		TestEqual(What(TEXT("the HP after the guard was held")), Fixture.HP(), LowHP);

		const bool bChargeLeft = Fixture.Charges() >= 1.f;
		Fixture.Press(BFGameplayTags::InputTag_Flask);
		Fixture.Tick();
		TestEqual(What(TEXT("a new Flask press drinks from the guard only with a charge")), Fixture.IsDrinking(), bChargeLeft);
		TestEqual(What(TEXT("a new Flask press lowers the guard only with a charge")), Fixture.Has(BFGameplayTags::State_Guard), !bChargeLeft);
	}
	return true;
}

bool FBFFlaskEarlyPressTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.Drink(*this))
	{
		return false;
	}
	const FTimes Times = Fixture.Times();
	Fixture.TickUntil([&]() { return Fixture.FlaskPosition() >= Times.InputOpens - 0.15f; }, 1.0);
	TestFalse(TEXT("The Flask input window is not open yet"), Fixture.Has(BFGameplayTags::State_InputWindow_Flask));
	Fixture.Press(BFGameplayTags::InputTag_Flask);
	Fixture.Tick();
	TestTrue(TEXT("A press before the input window is held"), Fixture.IsFlaskPressHeld());
	TestFalse(TEXT("A press before the input window expires"), Fixture.IsFlaskPressHeld() && Fixture.ASC->GetBufferedInput()->WaitsForCancelWindow());
	Fixture.TickUntil([&]() { return !Fixture.IsDrinking(); }, 4.0);
	TestEqual(TEXT("A press before the input window does not chain"), Fixture.Charges(), MaxCharges - 1.f);

	if (!Fixture.Drink(*this))
	{
		return false;
	}
	Fixture.TickUntil([&]() { return Fixture.Has(BFGameplayTags::State_InputWindow_Flask); }, 1.0);
	AddInfo(FString::Printf(TEXT("Flask input window open at montage %.4f s"), Fixture.FlaskPosition()));
	TestTrue(TEXT("The Flask input window opens where the montage has it"), Fixture.IsNear(Times.InputOpens));
	Fixture.Press(BFGameplayTags::InputTag_Flask);
	Fixture.Tick();
	TestTrue(TEXT("A press in the input window waits for the Flask cancel window"), Fixture.IsFlaskPressHeld() && Fixture.ASC->GetBufferedInput()->WaitsForCancelWindow());
	Fixture.TickUntil([&]() { return !Fixture.IsDrinking(); }, 4.0);
	TestEqual(TEXT("A press in the input window chains"), Fixture.Charges(), MaxCharges - 3.f);
	return true;
}

bool FBFFlaskDrawAgainEmptyTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	Fixture.SetCharges(1.f);
	if (!Fixture.Drink(*this))
	{
		return false;
	}
	const float Late = Fixture.Times().ChainOpens + 0.25f;
	Fixture.TickUntil([&]() { return Fixture.FlaskPosition() >= Late; }, 3.0);
	TestEqual(TEXT("The last charge is spent"), Fixture.Charges(), 0.f);
	const float HP = Fixture.HP();
	Fixture.Press(BFGameplayTags::InputTag_Flask);
	Fixture.Tick();
	TestFalse(TEXT("A press at 0 charges is not held"), Fixture.IsFlaskPressHeld());
	float LastPosition = 0.f;
	bool bRestarted = false;
	Fixture.TickUntil([&]()
	{
		const float P = Fixture.FlaskPosition();
		bRestarted |= P >= 0.f && P < LastPosition;
		LastPosition = P;
		return !Fixture.IsDrinking();
	}, 3.0);
	TestFalse(TEXT("No new drink at 0 charges"), bRestarted);

	Fixture.Press(BFGameplayTags::InputTag_Flask);
	Fixture.AdvanceFor(1.5);
	TestFalse(TEXT("The Flask does not start at 0 charges"), Fixture.IsDrinking());
	TestFalse(TEXT("No State.Recovering at 0 charges"), Fixture.Has(BFGameplayTags::State_Recovering));
	TestTrue(TEXT("The weapon stays visible"), Fixture.WeaponVisible());
	TestFalse(TEXT("The Flask bottle stays hidden"), Fixture.BottleVisible());
	TestEqual(TEXT("No heal at 0 charges"), Fixture.HP(), HP);
	TestEqual(TEXT("Charges stay at 0"), Fixture.Charges(), 0.f);
	return true;
}

bool FBFFlaskChainOpenBoundaryTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	// The only boundary is the chain open notify. A press held before it chains there; any press after it waits until the bottle is put
	// away and draws it again from 0, whatever the frame. A held move input changes neither.
	enum class EPress : uint8
	{
		AfterHeal,
		JustBeforeChainOpens,
		FirstFrameAfter,
		WhileStowing
	};
	struct FCase
	{
		const TCHAR* Name;
		EPress Press;
		bool bWalk;
		bool bChains;
	};
	const FCase Cases[] = {
		{ TEXT("After the heal while walking"), EPress::AfterHeal, true, true },
		{ TEXT("Just before the chain opens"), EPress::JustBeforeChainOpens, false, true },
		{ TEXT("The first frame past the chain open notify"), EPress::FirstFrameAfter, false, false },
		{ TEXT("While the bottle is put away"), EPress::WhileStowing, false, false },
		{ TEXT("While the bottle is put away and walking"), EPress::WhileStowing, true, false },
	};
	for (const FCase& Case : Cases)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this) || !Fixture.Drink(*this))
		{
			return false;
		}
		const FTimes Times = Fixture.Times();
		if (Case.bWalk)
		{
			Fixture.Player->ApplyMoveInput(FVector2D(0.f, 1.f));
		}
		if (Case.Press == EPress::JustBeforeChainOpens)
		{
			const float PressAt = Times.ChainOpens - 0.01f;
			Fixture.TickUntil([&]() { return Fixture.FlaskPosition() + TickSeconds >= PressAt; }, 3.0);
			Fixture.Tick(FMath::Max(PressAt - Fixture.FlaskPosition(), 0.001f));
		}
		else
		{
			const float PressAt = Case.Press == EPress::AfterHeal ? Times.Heal + 0.2f : Case.Press == EPress::WhileStowing ? Times.ChainOpens + 0.25f : Times.ChainOpens;
			Fixture.TickUntil([&]() { return Fixture.FlaskPosition() >= PressAt; }, 3.0);
		}
		const float PressedAt = Fixture.FlaskPosition();
		Fixture.Press(BFGameplayTags::InputTag_Flask);
		TestTrue(FString::Printf(TEXT("%s: the press is held"), Case.Name), Fixture.IsFlaskPressHeld() && Fixture.ASC->GetBufferedInput()->WaitsForCancelWindow());

		float LastPosition = PressedAt;
		float JumpedFrom = -1.f;
		float JumpedTo = -1.f;
		int32 BottleHiddenTicks = 0;
		Fixture.TickUntil([&]()
		{
			const float P = Fixture.FlaskPosition();
			if (P >= 0.f && P < LastPosition)
			{
				JumpedFrom = LastPosition;
				JumpedTo = P;
				return true;
			}
			BottleHiddenTicks += Fixture.BottleVisible() ? 0 : 1;
			LastPosition = P >= 0.f ? P : LastPosition;
			return !Fixture.IsDrinking();
		}, 1.5);
		AddInfo(FString::Printf(TEXT("Press at montage %.4f s (%s): jumped from %.4f s to %.4f s"), PressedAt, Case.Name, JumpedFrom, JumpedTo));
		if (!TestTrue(FString::Printf(TEXT("%s: the press plays another drink"), Case.Name), JumpedTo >= 0.f))
		{
			continue;
		}
		if (Case.bChains)
		{
			// JumpedFrom is the position before the frame that passes the notify: the chain runs inside that frame, at the notify.
			TestTrue(FString::Printf(TEXT("%s: the press chains in the frame that passes the chain open notify"), Case.Name), JumpedFrom < Times.ChainOpens && JumpedFrom + FrameTolerance >= Times.ChainOpens);
			TestTrue(FString::Printf(TEXT("%s: the chain goes back to the rewind notify"), Case.Name), JumpedTo >= Times.Rewind && JumpedTo <= Times.Rewind + 2.f * FrameTolerance);
		}
		else
		{
			TestTrue(FString::Printf(TEXT("%s: the press waits until the bottle is put away"), Case.Name), JumpedFrom >= Times.WeaponShows - WindowTolerance && JumpedFrom <= Times.WeaponShows + 2.f * FrameTolerance);
			TestTrue(FString::Printf(TEXT("%s: the new drink starts from the draw"), Case.Name), JumpedTo < 2.f * FrameTolerance);
			TestFalse(FString::Printf(TEXT("%s: the hand is empty at the start of the new draw"), Case.Name), Fixture.BottleVisible());
			TestEqual(FString::Printf(TEXT("%s: the bottle stays in the hand until then"), Case.Name), BottleHiddenTicks, 0);
			TestFalse(FString::Printf(TEXT("%s: the sword stays away for the new drink"), Case.Name), Fixture.WeaponVisible());
		}
		TestEqual(FString::Printf(TEXT("%s: nothing spent before the next heal"), Case.Name), Fixture.Charges(), MaxCharges - 1.f);
		const bool bHealed = Fixture.TickUntil([&]() { return Fixture.Charges() < MaxCharges - 1.f || !Fixture.IsDrinking(); }, 2.0);
		if (TestTrue(FString::Printf(TEXT("%s: the next drink heals"), Case.Name), bHealed && Fixture.Charges() < MaxCharges - 1.f))
		{
			TestEqual(FString::Printf(TEXT("%s: the next drink heals at the heal notify"), Case.Name), Fixture.FlaskPosition(), Times.Heal, FrameTolerance);
		}
		LastPosition = 0.f;
		Fixture.TickUntil([&]() { const float P = Fixture.FlaskPosition(); if (P > 0.f) { LastPosition = P; } return !Fixture.IsDrinking(); }, 3.0);
		TestEqual(FString::Printf(TEXT("%s: two drinks spend two charges"), Case.Name), Fixture.Charges(), MaxCharges - 2.f);
		TestTrue(FString::Printf(TEXT("%s: the sword is back after the drink"), Case.Name), Fixture.WeaponVisible());
		if (Case.bWalk)
		{
			TestTrue(FString::Printf(TEXT("%s: the move input ends the second drink at the move cancel (%.4f s)"), Case.Name, LastPosition),
				LastPosition >= Times.MoveOpens - FrameTolerance && LastPosition < Times.MoveOpens + 0.1f);
		}
	}
	return true;
}

bool FBFFlaskChainLowFrameRateTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	// The chain open notify fires at its montage position however long the frame is, so a slow frame does not step over it.
	for (const float LowFrameSeconds : { 0.1f, 0.25f })
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this) || !Fixture.Drink(*this))
		{
			return false;
		}
		const FTimes Times = Fixture.Times();
		Fixture.TickUntil([&]() { return Fixture.FlaskPosition() >= Times.Heal + 0.2f; }, 2.0);
		Fixture.Press(BFGameplayTags::InputTag_Flask);
		const int32 Fps = FMath::RoundToInt(1.f / LowFrameSeconds);
		float RewoundFrom = -1.f;
		float RewoundTo = -1.f;
		float LastPosition = 0.f;
		int32 OutOfPoseFrames = 0;
		for (int32 Frame = 0; Frame < 30 && RewoundTo < 0.f; ++Frame)
		{
			Fixture.Tick(LowFrameSeconds);
			OutOfPoseFrames += Fixture.FlaskMontageInPose() ? 0 : 1;
			const float P = Fixture.FlaskPosition();
			if (P >= 0.f && P < LastPosition)
			{
				RewoundFrom = LastPosition;
				RewoundTo = P;
				AddInfo(FString::Printf(TEXT("At %d fps the held press ran after montage %.4f s, now %.4f s"), Fps, LastPosition, P));
			}
			LastPosition = P;
		}
		if (!TestTrue(FString::Printf(TEXT("At %d fps a held Flask press plays another drink"), Fps), RewoundTo >= 0.f))
		{
			return false;
		}
		Fixture.Tick(LowFrameSeconds);
		OutOfPoseFrames += Fixture.FlaskMontageInPose() ? 0 : 1;
		TestTrue(FString::Printf(TEXT("At %d fps the held press chains in the frame that passes the chain open notify"), Fps), RewoundFrom < Times.ChainOpens && RewoundFrom >= Times.ChainOpens - LowFrameSeconds - WindowTolerance);
		TestEqual(FString::Printf(TEXT("At %d fps the chain keeps the montage clock: it goes back from where the old play would be"), Fps), RewoundTo,
			RewoundFrom + LowFrameSeconds - (Times.ChainOpens - Times.Rewind), WindowTolerance);
		TestEqual(FString::Printf(TEXT("At %d fps the Flask montage stays in the pose through the chain"), Fps), OutOfPoseFrames, 0);
		TestTrue(FString::Printf(TEXT("At %d fps the bottle stays in the hand"), Fps), Fixture.BottleVisible());
		Fixture.TickUntil([&]() { return Fixture.Charges() < MaxCharges - 1.f || !Fixture.IsDrinking(); }, 2.0);
		TestEqual(FString::Printf(TEXT("At %d fps the held press heals once more"), Fps), Fixture.Charges(), MaxCharges - 2.f);
	}
	return true;
}

bool FBFFlaskWalkingMoveCancelTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.Drink(*this))
	{
		return false;
	}
	const FTimes Times = Fixture.Times();
	const float WalkSpeed = Fixture.Player->MovementSettings->WalkSpeed;
	Fixture.Player->ApplyMoveInput(FVector2D(0.f, 1.f));
	Fixture.TickUntil([&]() { return Fixture.FlaskPosition() >= Times.ChainOpens + 0.2f; }, 2.0);
	TestTrue(TEXT("A held move input does not end the drink when the attack and guard open"), Fixture.IsDrinking());
	TestTrue(TEXT("The drink still holds the walk speed after the attack and guard open"), Fixture.Has(BFGameplayTags::State_Recovering) && FMath::IsNearlyEqual(Fixture.Player->GetCharacterMovement()->MaxWalkSpeed, WalkSpeed, 0.01f));
	TestFalse(TEXT("The move cancel window is not open yet"), Fixture.Has(BFGameplayTags::State_CancelWindow_Move));

	float LastPosition = 0.f;
	Fixture.TickUntil([&]() { const float P = Fixture.FlaskPosition(); if (P > 0.f) { LastPosition = P; } return !Fixture.IsDrinking(); }, 2.0);
	AddInfo(FString::Printf(TEXT("Walking drink ends at montage %.4f s"), LastPosition));
	TestFalse(TEXT("The move cancel ends the drink"), Fixture.IsDrinking());
	TestTrue(TEXT("The walking drink ends at the move cancel time"), LastPosition >= Times.MoveOpens - FrameTolerance && LastPosition < Times.MoveOpens + 2.f * FrameTolerance);
	TestTrue(TEXT("The weapon shows when the walking drink ends"), Fixture.WeaponVisible());
	TestFalse(TEXT("The Flask bottle goes when the walking drink ends"), Fixture.BottleVisible());
	return true;
}

bool FBFFlaskBlockingStatesTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	for (const FGameplayTag& Tag : TArray<FGameplayTag>{ BFGameplayTags::State_Dodge, BFGameplayTags::State_GuardHit, BFGameplayTags::State_GuardBreak,
		BFGameplayTags::State_HitReact, BFGameplayTags::State_Dead })
	{
		Fixture.ASC->AddLooseGameplayTag(Tag);
		Fixture.Press(BFGameplayTags::InputTag_Flask);
		Fixture.Tick();
		TestFalse(FString::Printf(TEXT("The Flask does not start during %s"), *Tag.ToString()), Fixture.IsDrinking());
		Fixture.AdvanceFor(BufferExpireSeconds);
		TestFalse(FString::Printf(TEXT("A held Flask press does not start during %s"), *Tag.ToString()), Fixture.IsDrinking());
		Fixture.ASC->RemoveLooseGameplayTag(Tag);
		Fixture.Tick();
		TestFalse(FString::Printf(TEXT("An expired Flask press does not start after %s"), *Tag.ToString()), Fixture.IsDrinking());
	}
	TestEqual(TEXT("No charge spent"), Fixture.Charges(), MaxCharges);
	return true;
}

#endif
