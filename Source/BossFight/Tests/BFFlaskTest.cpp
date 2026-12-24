#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFFlaskAbility.h"
#include "AbilitySystem/BFFlaskRules.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFPlayerMovementSettings.h"
#include "Combat/BFAttackDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Curves/CurveFloat.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "Tests/BFTestAttackRules.h"
#include "Tests/BFTestHitSweepActor.h"
#include "Tests/BFTestMontageWindows.h"
#include "Tests/BFTestStaminaCheat.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskRulesTest, "BossFight.Flask.Rules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskDataTest, "BossFight.Flask.Data",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskDrinkTest, "BossFight.Flask.DrinkHealsAndSpendsACharge",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskHitInterruptTest, "BossFight.Flask.HitInterruptsBeforeHeal",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskBlockedTest, "BossFight.Flask.BlockedByActions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskChainTest, "BossFight.Flask.ChainDrink",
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFlaskRespawnTest, "BossFight.Flask.RespawnRefills",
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
	const TCHAR* FlaskClassPath = TEXT("/Game/_BossFight/Player/Abilities/GA_Player_Flask.GA_Player_Flask_C");
	const TCHAR* InitFlaskPath = TEXT("/Game/_BossFight/Player/Data/GE_Player_InitFlask.GE_Player_InitFlask_C");
	const TCHAR* ClipPath = TEXT("/Game/_BossFight/Player/Animation/AS_Player_Potion_01.AS_Player_Potion_01");
	const FName UpperBodySlot(TEXT("UpperBody"));

	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float FrameTolerance = TickSeconds + 0.001f;
	constexpr float WindowTolerance = 0.002f;
	constexpr float MaxCharges = 4.f;
	constexpr float HealSeconds = 1.0f;
	constexpr float ChainRewindSeconds = 0.85f;
	constexpr float ChainHealIntervalSeconds = 0.8f;
	constexpr float InputOpenSeconds = 0.65f;
	constexpr float ActionsOpenSeconds = 1.65f;
	constexpr float WeaponRevealSeconds = 2.15f;
	// The bottle shows when the hand stops behind the right hip and goes when the sword comes back (user, 2026-12-10).
	constexpr float FlaskShowSeconds = 0.27f;
	constexpr float FlaskHideSeconds = 2.15f;
	constexpr float MoveOpenSeconds = 2.15f;
	constexpr float BlendInSeconds = 0.25f;
	constexpr float BlendOutSeconds = 0.9f;
	constexpr float CancelBlendOutSeconds = 0.5f;
	constexpr float BlendOutTriggerSeconds = 0.25f;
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

	// Montage positions of the drink, read from its notifies and windows.
	struct FTimes
	{
		float BottleShows = 0.f;
		float InputOpens = 0.f;
		float Rewind = 0.f;
		float Heal = 0.f;
		float ChainOpens = 0.f;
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

		~FFixture()
		{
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
			Times.ChainOpens = Flask.FindChainOpenMontagePosition().Get(-1.f);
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

bool FBFFlaskDataTest::RunTest(const FString& Parameters)
{
	using namespace BFFlaskTestData;

	const UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerClassPath);
	const UClass* FlaskClass = LoadClass<UBFFlaskAbility>(nullptr, FlaskClassPath);
	const UClass* InitFlaskClass = LoadClass<UGameplayEffect>(nullptr, InitFlaskPath);
	if (!TestNotNull(TEXT("BP_PlayerCharacter loads"), PlayerClass) || !TestNotNull(TEXT("GA_Player_Flask loads"), FlaskClass)
		|| !TestNotNull(TEXT("GE_Player_InitFlask loads"), InitFlaskClass))
	{
		return false;
	}
	const ABFPlayerCharacter* PlayerDefaults = GetDefault<ABFPlayerCharacter>(PlayerClass);
	bool bGranted = false;
	for (const FBFAbilityGrant& Grant : PlayerDefaults->StartupAbilities)
	{
		bGranted |= Grant.Ability.Get() == FlaskClass && Grant.InputTag == BFGameplayTags::InputTag_Flask;
	}
	TestTrue(TEXT("The Flask is granted on InputTag.Flask"), bGranted);
	bool bInitFlask = false;
	for (const TSubclassOf<UGameplayEffect>& Effect : PlayerDefaults->StartupEffects)
	{
		bInitFlask |= Effect.Get() == InitFlaskClass;
	}
	TestTrue(TEXT("The player starts with GE_Player_InitFlask"), bInitFlask);
	const UGameplayEffect* InitFlask = GetDefault<UGameplayEffect>(InitFlaskClass);
	float InitMax = 0.f;
	if (TestEqual(TEXT("GE_Player_InitFlask has one modifier"), InitFlask->Modifiers.Num(), 1))
	{
		TestTrue(TEXT("GE_Player_InitFlask sets MaxFlaskCharges"), InitFlask->Modifiers[0].Attribute == UBFPlayerAttributeSet::GetMaxFlaskChargesAttribute());
		InitFlask->Modifiers[0].ModifierMagnitude.GetStaticMagnitudeIfPossible(1.f, InitMax);
	}
	TestEqual(TEXT("MaxFlaskCharges is 4"), InitMax, MaxCharges);

	const UBFFlaskAbility* Flask = GetDefault<UBFFlaskAbility>(FlaskClass);
	TestNotNull(TEXT("The heal effect is set"), Flask->HealEffect.Get());
	TestNotNull(TEXT("The charge cost effect is set"), Flask->ChargeCostEffect.Get());
	if (Flask->HealEffect)
	{
		const UGameplayEffect* Heal = Flask->HealEffect->GetDefaultObject<UGameplayEffect>();
		if (TestEqual(TEXT("The heal has one modifier"), Heal->Modifiers.Num(), 1))
		{
			const FGameplayModifierInfo& Modifier = Heal->Modifiers[0];
			TestTrue(TEXT("The heal adds HP"), Modifier.Attribute == UBFCombatAttributeSet::GetHPAttribute() && Modifier.ModifierOp == EGameplayModOp::AddBase);
			TestEqual(TEXT("The heal is attribute based"), Modifier.ModifierMagnitude.GetMagnitudeCalculationType(), EGameplayEffectMagnitudeCalculation::AttributeBased);
		}
	}
	if (Flask->ChargeCostEffect)
	{
		const UGameplayEffect* Cost = Flask->ChargeCostEffect->GetDefaultObject<UGameplayEffect>();
		float Spend = 0.f;
		if (TestEqual(TEXT("The charge cost has one modifier"), Cost->Modifiers.Num(), 1))
		{
			TestTrue(TEXT("The charge cost spends FlaskCharges"), Cost->Modifiers[0].Attribute == UBFPlayerAttributeSet::GetFlaskChargesAttribute());
			Cost->Modifiers[0].ModifierMagnitude.GetStaticMagnitudeIfPossible(1.f, Spend);
		}
		TestEqual(TEXT("A drink spends one charge"), Spend, -1.f);
	}

	const UAnimMontage* Montage = Flask->FlaskMontage;
	if (!TestNotNull(TEXT("The Flask montage is set"), Montage))
	{
		return false;
	}
	TestEqual(TEXT("The Flask montage is AM_Player_Flask"), Montage->GetName(), FString(TEXT("AM_Player_Flask")));
	TestEqual(TEXT("The Flask plays on the upper body slot"), Montage->SlotAnimTracks.Num() > 0 ? Montage->SlotAnimTracks[0].SlotName : FName(), UpperBodySlot);
	TestEqual(TEXT("The Flask blends in over 0.25 s"), Montage->BlendIn.GetBlendTime(), BlendInSeconds, 0.001f);
	TestEqual(TEXT("The Flask blends out over 0.9 s"), Montage->BlendOut.GetBlendTime(), BlendOutSeconds, 0.001f);
	TestEqual(TEXT("The Flask blend out uses a custom curve"), Montage->BlendOut.GetBlendOption(), EAlphaBlendOption::Custom);
	const UCurveFloat* BlendOutCurve = Montage->BlendOut.GetCustomCurve();
	if (TestNotNull(TEXT("The Flask blend out curve is set"), BlendOutCurve))
	{
		TestEqual(TEXT("The blend out curve is Curve_Player_FlaskBlendOut"), BlendOutCurve->GetName(), FString(TEXT("Curve_Player_FlaskBlendOut")));
		TestEqual(TEXT("The blend out curve starts at 0"), BlendOutCurve->GetFloatValue(0.f), 0.f, 0.001f);
		TestEqual(TEXT("The blend out curve ends at 1"), BlendOutCurve->GetFloatValue(1.f), 1.f, 0.001f);
		// No snap at the start: the first 5% of the time moves less than 2% of the way.
		TestTrue(TEXT("The blend out starts slowly"), BlendOutCurve->GetFloatValue(0.05f) < 0.02f);
		// Fast early, long settle: past the middle of the way by 40% of the time, and almost done by 80%.
		TestTrue(TEXT("The blend out is past halfway at 40% of the time"), BlendOutCurve->GetFloatValue(0.4f) > 0.5f);
		TestTrue(TEXT("The blend out has settled by 80% of the time"), BlendOutCurve->GetFloatValue(0.8f) > 0.97f);
	}
	TestEqual(TEXT("A cancel blends the Flask out over 0.5 s"), Flask->CancelBlendOut.BlendTime, CancelBlendOutSeconds, 0.001f);
	TestEqual(TEXT("A cancel blends the Flask out with a hermite curve"), Flask->CancelBlendOut.BlendOption, EAlphaBlendOption::HermiteCubic);
	TestEqual(TEXT("The Flask blend out starts 0.25 s before the end"), Montage->BlendOutTriggerTime, BlendOutTriggerSeconds, 0.001f);
	const TOptional<float> HealPosition = Flask->FindHealMontagePosition();
	TestTrue(TEXT("The heal notify is in the montage"), HealPosition.IsSet());
	TestEqual(TEXT("The heal lands at 1.0 s"), HealPosition.Get(-1.f), HealSeconds, WindowTolerance);
	TestEqual(TEXT("The chain blend is an inertialization"), Flask->ChainBlendIn.BlendMode, EMontageBlendMode::Inertialization);
	const TOptional<float> RewindPosition = Flask->FindChainRewindMontagePosition();
	TestTrue(TEXT("The chain rewind notify is in the montage"), RewindPosition.IsSet());
	TestEqual(TEXT("A chain goes back to 0.85 s"), RewindPosition.Get(-1.f), ChainRewindSeconds, WindowTolerance);
	const TOptional<float> ChainOpenPosition = Flask->FindChainOpenMontagePosition();
	TestTrue(TEXT("The chain open notify is in the montage"), ChainOpenPosition.IsSet());
	TestEqual(TEXT("The chain opens at 1.65 s"), ChainOpenPosition.Get(-1.f), ActionsOpenSeconds, WindowTolerance);
	TestEqual(TEXT("A chain heals 0.8 s after the previous heal"), (ChainOpenPosition.Get(-1.f) - HealSeconds) + (HealSeconds - RewindPosition.Get(-1.f)), ChainHealIntervalSeconds, WindowTolerance);

	const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows = ReadGrantTagWindows(*Montage);
	const auto ExpectWindow = [&](const FGameplayTag& Tag, float Start, float End)
	{
		const TArray<FBFTestMontageWindow>* Found = Windows.Find(Tag);
		if (TestTrue(FString::Printf(TEXT("%s has one window"), *Tag.ToString()), Found && Found->Num() == 1))
		{
			TestEqual(FString::Printf(TEXT("%s opens at %.2f s"), *Tag.ToString(), Start), (*Found)[0].Start, Start, WindowTolerance);
			TestEqual(FString::Printf(TEXT("%s closes at %.2f s"), *Tag.ToString(), End), (*Found)[0].End, End, WindowTolerance);
		}
	};
	const auto ExpectWindows = [&](const FGameplayTag& Tag, const TArray<FBFTestMontageWindow>& Expected)
	{
		const TArray<FBFTestMontageWindow>* Found = Windows.Find(Tag);
		TArray<FBFTestMontageWindow> Sorted = Found ? *Found : TArray<FBFTestMontageWindow>();
		Sorted.Sort([](const FBFTestMontageWindow& A, const FBFTestMontageWindow& B) { return A.Start < B.Start; });
		if (TestEqual(FString::Printf(TEXT("%s has %d windows"), *Tag.ToString(), Expected.Num()), Sorted.Num(), Expected.Num()))
		{
			for (int32 Index = 0; Index < Expected.Num(); ++Index)
			{
				TestEqual(FString::Printf(TEXT("%s window %d opens at %.2f s"), *Tag.ToString(), Index, Expected[Index].Start), Sorted[Index].Start, Expected[Index].Start, WindowTolerance);
				TestEqual(FString::Printf(TEXT("%s window %d closes at %.2f s"), *Tag.ToString(), Index, Expected[Index].End), Sorted[Index].End, Expected[Index].End, WindowTolerance);
			}
		}
	};
	ExpectWindow(BFGameplayTags::State_WeaponHidden, 0.f, WeaponRevealSeconds);
	ExpectWindow(BFGameplayTags::State_FlaskVisible, FlaskShowSeconds, FlaskHideSeconds);
	{
		FFixture Fixture;
		if (Fixture.Spawn(*this) && Fixture.Drink(*this))
		{
			const bool bOpen = Fixture.TickUntil([&]() { return Fixture.Has(BFGameplayTags::State_FlaskVisible) && Fixture.Has(BFGameplayTags::State_InputWindow_Flask); }, 1.0);
			TestTrue(TEXT("State.FlaskVisible and State.InputWindow.Flask open during the drink"), bOpen);
			Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
			Fixture.TickUntil([&]() { return Fixture.Has(BFGameplayTags::State_Dodge); }, 0.5);
			TestFalse(TEXT("A roll cancels the drink"), Fixture.IsDrinking());
			TestFalse(TEXT("A cancel closes State.FlaskVisible"), Fixture.Has(BFGameplayTags::State_FlaskVisible));
			TestFalse(TEXT("A cancel closes State.InputWindow.Flask"), Fixture.Has(BFGameplayTags::State_InputWindow_Flask));
		}
	}
	TestTrue(TEXT("The Flask input window tag is State.InputWindow.Flask"), Flask->InputWindowTag == BFGameplayTags::State_InputWindow_Flask);
	TestTrue(TEXT("The Flask cancel window tag is State.CancelWindow.Flask"), Flask->InputCancelWindowTag == BFGameplayTags::State_CancelWindow_Flask);
	// A press from 0.65 s is held without expiring; one held at the chain open notify (1.65 s) chains, a later one runs at 2.15 s.
	ExpectWindow(BFGameplayTags::State_InputWindow_Flask, InputOpenSeconds, WeaponRevealSeconds);
	ExpectWindow(BFGameplayTags::State_CancelWindow_Flask, WeaponRevealSeconds, Montage->GetPlayLength());
	for (const FGameplayTag& Tag : TArray<FGameplayTag>{ BFGameplayTags::State_CancelWindow_Attack, BFGameplayTags::State_CancelWindow_Guard })
	{
		ExpectWindow(Tag, ActionsOpenSeconds, Montage->GetPlayLength());
	}
	ExpectWindow(BFGameplayTags::State_CancelWindow_Move, MoveOpenSeconds, Montage->GetPlayLength());
	TestFalse(TEXT("The Flask montage has no dodge window: a roll always cancels it"), Windows.Contains(BFGameplayTags::State_CancelWindow_Dodge));

	const UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, ClipPath);
	if (TestNotNull(TEXT("AS_Player_Potion_01 loads"), Clip))
	{
		TestFalse(TEXT("AS_Player_Potion_01 has root motion off"), Clip->bEnableRootMotion);
	}

	for (const TCHAR* MontageName : { TEXT("AM_Player_AttackLight_1"), TEXT("AM_Player_AttackLight_2"), TEXT("AM_Player_AttackLight_3"), TEXT("AM_Player_DodgeRoll_F"),
		TEXT("AM_Player_DodgeRoll_L"), TEXT("AM_Player_DodgeRoll_R"), TEXT("AM_Player_DodgeRoll_BL"), TEXT("AM_Player_DodgeRoll_BR"), TEXT("AM_Player_Backstep") })
	{
		const UAnimMontage* Action = LoadObject<UAnimMontage>(nullptr, *FString::Printf(TEXT("/Game/_BossFight/Player/Animation/%s.%s"), MontageName, MontageName));
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), MontageName), Action))
		{
			continue;
		}
		const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> ActionWindows = ReadGrantTagWindows(*Action);
		const TArray<FBFTestMontageWindow>* Move = ActionWindows.Find(BFGameplayTags::State_CancelWindow_Move);
		const TArray<FBFTestMontageWindow>* FlaskWindow = ActionWindows.Find(BFGameplayTags::State_CancelWindow_Flask);
		if (TestTrue(FString::Printf(TEXT("%s has one move and one Flask window"), MontageName), Move && FlaskWindow && Move->Num() == 1 && FlaskWindow->Num() == 1))
		{
			TestEqual(FString::Printf(TEXT("%s: the Flask window opens with the move window"), MontageName), (*FlaskWindow)[0].Start, (*Move)[0].Start, WindowTolerance);
			TestEqual(FString::Printf(TEXT("%s: the Flask window ends with the move window"), MontageName), (*FlaskWindow)[0].End, (*Move)[0].End, WindowTolerance);
		}
	}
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

	const bool bHealed = Fixture.TickUntil([&]() { return Fixture.Charges() < MaxCharges; }, 2.0);
	if (!TestTrue(TEXT("The heal lands"), bHealed))
	{
		return false;
	}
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
			const float Late = Fixture.Times().ChainOpens + 0.15f;
			Fixture.TickUntil([&]() { return Fixture.FlaskPosition() >= Late; }, 2.0);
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

bool FBFFlaskRespawnTest::RunTest(const FString& Parameters)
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
	Fixture.AdvanceFor(0.5);
	Fixture.Player->Respawn();
	Fixture.Tick();
	TestEqual(TEXT("Respawn refills the Flask"), Fixture.Charges(), MaxCharges);
	TestTrue(TEXT("Respawn shows the weapon"), Fixture.WeaponVisible());
	TestFalse(TEXT("Respawn hides the Flask bottle"), Fixture.BottleVisible());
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
