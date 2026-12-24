#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFDeathAbility.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFHitReactionAbility.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "AnimNotifies/AnimNotify_PlayMontageNotify.h"
#include "Character/BFDamageReactionSettings.h"
#include "Character/BFDeathRules.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageRules.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Tests/BFTestAttackRules.h"
#include "Tests/BFTestDissolve.h"
#include "Tests/BFTestHitSweepActor.h"
#include "Tests/BFTestMontageWindows.h"
#include "Tests/BFTestStaminaCheat.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitReactionDataTest, "BossFight.HitReaction.Data",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPlayerHitTest, "BossFight.HitReaction.PlayerIsHit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitReactionBlockingTest, "BossFight.HitReaction.BlocksUntilCancelWindows",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitReactionInputTest, "BossFight.HitReaction.InputBeforeAndAfterHit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitReactionCancelsActionsTest, "BossFight.HitReaction.CancelsActions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitReactionRestartTest, "BossFight.HitReaction.RehitRestarts",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFHitAndDodgeSameFrameTest, "BossFight.HitReaction.DodgeAndHitSameFrame",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPlayerDeathTest, "BossFight.Death.OutOfHP",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPlayerDeadProneTest, "BossFight.Death.ProneBodyBelowHigherSweep",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPlayerRespawnTest, "BossFight.Death.Respawn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFHitReactionTestData
{
	using BFTestMontageWindows::FBFTestMontageWindow;
	using BFTestMontageWindows::FindWindow;
	using BFTestMontageWindows::ReadGrantTagWindows;

	const TCHAR* PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* DamageEffectClassPath = TEXT("/Game/_BossFight/Shared/GE_Damage.GE_Damage_C");
	const TCHAR* AbilityFolder = TEXT("/Game/_BossFight/Player/Abilities");
	const TCHAR* HitReactionClassName = TEXT("GA_Player_HitReaction_C");
	const TCHAR* DeathClassName = TEXT("GA_Player_Death_C");
	const TCHAR* DodgeRollClassName = TEXT("GA_Player_DodgeRoll_C");
	const TCHAR* LightAttackClassName = TEXT("GA_Player_AttackLight_C");

	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float FrameTolerance = TickSeconds + 0.001f;
	constexpr float WindowTolerance = 0.002f;
	constexpr float BufferedStartTolerance = 0.03f;
	// Past the end of the dissolve, and past the 5.5 s after which the player used to stand up on its own.
	constexpr double DeadWatchSeconds = 8.0;
	constexpr double LyingCheckSeconds = 3.0;
	constexpr float HitAttackPower = BFTestAttackRules::AttackPower;
	constexpr float LethalAttackPower = 100000.f;
	constexpr float AttackerDistance = BFTestAttackRules::AttackerDistance;
	constexpr float SweepRadius = BFTestAttackRules::SweepRadius;
	constexpr float RollIFramesEndSeconds = 0.43f;

	FString AbilityClassPath(const TCHAR* Name)
	{
		const FString Asset = FString(Name).LeftChop(2);
		return FString::Printf(TEXT("%s/%s.%s"), AbilityFolder, *Asset, Name);
	}

	struct FActivation
	{
		double Seconds = 0.0;
		FString Ability;
	};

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

		virtual FString DiagnosticMessage() override { return TEXT("BFHitReactionTest action"); }
	};

	struct FFixture
	{
		FBFScopedStaminaCostWaive CheatOff{0};
		FBFTestWorld World;
		ABFPlayerCharacter* Player = nullptr;
		UBFAbilitySystemComponent* ASC = nullptr;
		ABFTestHitSweepActor* Attacker = nullptr;
		TArray<FActivation> Activations;
		int32 StaminaSpends = 0;
		double StartSeconds = 0.0;
		FActionTickFunction PrePhysicsTick;
		FActionTickFunction PostPhysicsTick;

		~FFixture()
		{
			for (FActionTickFunction* TickFunction : { &PrePhysicsTick, &PostPhysicsTick })
			{
				if (TickFunction->IsTickFunctionRegistered())
				{
					TickFunction->UnRegisterTickFunction();
				}
			}
		}

		bool Spawn(FAutomationTestBase& Test, float AttackPower = HitAttackPower)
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

			Attacker = World.Get()->SpawnActorDeferred<ABFTestHitSweepActor>(ABFTestHitSweepActor::StaticClass(), FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!Test.TestNotNull(TEXT("Test hit sweep actor spawns"), Attacker))
			{
				return false;
			}
			Attacker->AttackDefinition = NewObject<UBFAttackDefinition>(Attacker);
			Attacker->DamageEffect = DamageEffectClass;
			Attacker->AttackPower = AttackPower;
			Attacker->Radius = SweepRadius;
			Attacker->FinishSpawning(FTransform::Identity);

			for (FActionTickFunction* TickFunction : { &PrePhysicsTick, &PostPhysicsTick })
			{
				TickFunction->bCanEverTick = true;
				TickFunction->RegisterTickFunction(World.Get()->PersistentLevel);
			}
			PrePhysicsTick.TickGroup = TG_PrePhysics;
			PostPhysicsTick.TickGroup = TG_PostPhysics;
			Player->GetCharacterMovement()->PrimaryComponentTick.AddPrerequisite(Player, PrePhysicsTick);
			Player->GetMesh()->PrimaryComponentTick.AddPrerequisite(Player, PrePhysicsTick);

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
			Tick();
			StartSeconds = World.Get()->GetTimeSeconds();
			return Test.TestFalse(TEXT("The cheat is off for the test"), ASC->IsStaminaCostWaived());
		}

		double Now() const { return World.Get()->GetTimeSeconds() - StartSeconds; }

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

		void Press(const FGameplayTag& InputTag) const
		{
			ASC->AbilityInputTagPressed(InputTag);
			ASC->AbilityInputTagReleased(InputTag);
		}

		void PressInFrame(const FGameplayTag& InputTag)
		{
			PrePhysicsTick.Action = [this, InputTag]() { Press(InputTag); };
			Tick();
		}

		void AimFrom(const FVector& Direction) const
		{
			const FVector AttackerLocation = Player->GetActorLocation() + Direction * AttackerDistance;
			Attacker->SetActorLocation(AttackerLocation);
			Attacker->SweepStart = ABFTestHitSweepActor::GetChestPoint(*Player) - AttackerLocation;
			Attacker->SweepEnd = Attacker->SweepStart;
		}

		int32 HitFrom(const FVector& Direction) const
		{
			AimFrom(Direction);
			return Attacker->FireSweep();
		}

		void HitInFrame(const FVector& Direction)
		{
			AimFrom(Direction);
			PostPhysicsTick.Action = [this]() { Attacker->FireSweep(); };
			Tick();
		}

		float HP() const { return ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()); }
		float MaxHP() const { return ASC->GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute()); }
		float Stamina() const { return ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetStaminaAttribute()); }
		float MaxStamina() const { return ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetMaxStaminaAttribute()); }
		bool Has(const FGameplayTag& Tag) const { return ASC->HasMatchingGameplayTag(Tag); }

		float ExpectedDamage(float AttackPower) const
		{
			return BFDamageRules::CalculatePhysicalDamage(AttackPower, Attacker->AttackDefinition->AttackMultiplier,
				ASC->GetNumericAttribute(UBFCombatAttributeSet::GetDamageNegationPhysicalAttribute()));
		}

		int32 Count(const TCHAR* ClassName) const
		{
			int32 Result = 0;
			for (const FActivation& Activation : Activations)
			{
				Result += Activation.Ability == ClassName ? 1 : 0;
			}
			return Result;
		}

		const FActivation* Last(const TCHAR* ClassName) const
		{
			for (int32 Index = Activations.Num() - 1; Index >= 0; --Index)
			{
				if (Activations[Index].Ability == ClassName)
				{
					return &Activations[Index];
				}
			}
			return nullptr;
		}

		UAnimMontage* ActiveMontage() const
		{
			const UAnimInstance* AnimInstance = Player->GetMesh()->GetAnimInstance();
			return AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
		}

		float MontagePosition(const UAnimMontage* Montage) const
		{
			const UAnimInstance* AnimInstance = Player->GetMesh()->GetAnimInstance();
			return AnimInstance && Montage ? AnimInstance->Montage_GetPosition(Montage) : -1.f;
		}

		bool IsActive(const TCHAR* ClassName) const
		{
			for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
			{
				if (Spec.Ability && Spec.Ability->GetClass()->GetName() == ClassName)
				{
					return Spec.IsActive();
				}
			}
			return false;
		}

		float AdvanceUntilTag(const FGameplayTag& Tag, const UAnimMontage* Montage, double MaxSeconds)
		{
			while (!Has(Tag) && Now() < MaxSeconds)
			{
				Tick();
			}
			return Has(Tag) ? MontagePosition(Montage) : -1.f;
		}
	};

	TOptional<float> FindRestPosition(const UBFDeathAbility& Death)
	{
		for (const FAnimNotifyEvent& Event : Death.DeathMontage ? Death.DeathMontage->Notifies : TArray<FAnimNotifyEvent>())
		{
			const UAnimNotify_PlayMontageNotify* Notify = Cast<UAnimNotify_PlayMontageNotify>(Event.Notify);
			if (Notify && !Death.RestNotifyName.IsNone() && FName(Notify->GetNotifyName()) == Death.RestNotifyName)
			{
				return Event.GetTriggerTime();
			}
		}
		return {};
	}

	const FVector FromFront(1.f, 0.f, 0.f);
	const FVector FromBack(-1.f, 0.f, 0.f);
	const FVector FromRight(0.f, 1.f, 0.f);
	const FVector FromLeft(0.f, -1.f, 0.f);

	const FGameplayTagContainer& GetAbilityTagContainer(const UGameplayAbility& Ability, const TCHAR* PropertyName)
	{
		static const FGameplayTagContainer Empty;
		const FStructProperty* Property = FindFProperty<FStructProperty>(UGameplayAbility::StaticClass(), PropertyName);
		const FGameplayTagContainer* Tags = Property ? Property->ContainerPtrToValuePtr<FGameplayTagContainer>(&Ability) : nullptr;
		return Tags ? *Tags : Empty;
	}
}

bool FBFHitReactionDataTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionTestData;

	const UClass* HitReactionClass = LoadClass<UBFHitReactionAbility>(nullptr, *AbilityClassPath(HitReactionClassName));
	const UClass* DeathClass = LoadClass<UBFDeathAbility>(nullptr, *AbilityClassPath(DeathClassName));
	if (!TestNotNull(TEXT("GA_Player_HitReaction loads"), HitReactionClass) || !TestNotNull(TEXT("GA_Player_Death loads"), DeathClass))
	{
		return false;
	}

	const UBFHitReactionAbility* HitReaction = GetDefault<UBFHitReactionAbility>(HitReactionClass);
	const EBFHitDirection Directions[] = { EBFHitDirection::Front, EBFHitDirection::Back, EBFHitDirection::Left, EBFHitDirection::Right };
	const UAnimMontage* Front = HitReaction->HitReactionMontages.FindRef(EBFHitDirection::Front);
	if (!TestNotNull(TEXT("The front montage is set"), Front))
	{
		return false;
	}
	for (const EBFHitDirection Direction : Directions)
	{
		const UAnimMontage* Montage = HitReaction->HitReactionMontages.FindRef(Direction);
		if (!TestNotNull(FString::Printf(TEXT("%s montage is set"), *UEnum::GetValueAsString(Direction)), Montage))
		{
			continue;
		}
		const FString Name = Montage->GetName();
		TestTrue(FString::Printf(TEXT("%s has root motion"), *Name), Montage->HasRootMotion());
		const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows = ReadGrantTagWindows(*Montage);
		for (const FGameplayTag& Tag : TArray<FGameplayTag>{ BFGameplayTags::State_CancelWindow_Dodge, BFGameplayTags::State_CancelWindow_Guard,
			BFGameplayTags::State_CancelWindow_Attack, BFGameplayTags::State_CancelWindow_Move })
		{
			if (TestEqual(FString::Printf(TEXT("%s has one %s window"), *Name, *Tag.ToString()), Windows.FindRef(Tag).Num(), 1))
			{
				TestEqual(FString::Printf(TEXT("%s: %s opens when the front montage's does"), *Name, *Tag.ToString()), Windows[Tag][0].Start, FindWindow(*Front, Tag).Start, WindowTolerance);
				TestEqual(FString::Printf(TEXT("%s: %s stays open to the end"), *Name, *Tag.ToString()), Windows[Tag][0].End, Montage->GetPlayLength(), WindowTolerance);
			}
		}
		const TArray<FBFTestMontageWindow> Input = Windows.FindRef(BFGameplayTags::State_InputWindow_Dodge);
		if (TestEqual(FString::Printf(TEXT("%s has one dodge input window"), *Name), Input.Num(), 1))
		{
			TestEqual(FString::Printf(TEXT("%s: a dodge can be pressed from the start"), *Name), Input[0].Start, 0.f, WindowTolerance);
			TestEqual(FString::Printf(TEXT("%s: a dodge can be pressed until it can start"), *Name), Input[0].End, FindWindow(*Montage, BFGameplayTags::State_CancelWindow_Dodge).Start, WindowTolerance);
		}
	}

	TestTrue(TEXT("The death montage has the rest notify"), FindRestPosition(*GetDefault<UBFDeathAbility>(DeathClass)).IsSet());

	struct FGatedAbility
	{
		const TCHAR* ClassName;
		FGameplayTag CancelWindow;
		bool bBuffered;
	};
	const FGatedAbility Gated[] = {
		{ LightAttackClassName, BFGameplayTags::State_CancelWindow_Attack, true },
		{ DodgeRollClassName, BFGameplayTags::State_CancelWindow_Dodge, true },
		{ TEXT("GA_Player_Backstep_C"), BFGameplayTags::State_CancelWindow_Dodge, true },
		{ TEXT("GA_Player_Sprint_C"), BFGameplayTags::State_CancelWindow_Move, false },
		{ TEXT("GA_Player_Guard_C"), BFGameplayTags::State_CancelWindow_Guard, false },
	};
	for (const FGatedAbility& Entry : Gated)
	{
		const UClass* AbilityClass = LoadClass<UBFGameplayAbility>(nullptr, *AbilityClassPath(Entry.ClassName));
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Entry.ClassName), AbilityClass))
		{
			continue;
		}
		const UBFGameplayAbility* Ability = GetDefault<UBFGameplayAbility>(AbilityClass);
		TestTrue(FString::Printf(TEXT("%s is blocked by the hit reaction"), Entry.ClassName), Ability->bBlockedByHitReaction);
		TestEqual(FString::Printf(TEXT("%s waits for its hit reaction cancel window"), Entry.ClassName), Ability->HitReactionCancelWindowTag, Entry.CancelWindow);
		TestTrue(FString::Printf(TEXT("%s ends the hit reaction"), Entry.ClassName), GetAbilityTagContainer(*Ability, TEXT("CancelAbilitiesWithTag")).HasTagExact(BFGameplayTags::Ability_Player_Reaction_HitReact));
		TestTrue(FString::Printf(TEXT("%s is blocked by State.Dead"), Entry.ClassName), GetAbilityTagContainer(*Ability, TEXT("ActivationBlockedTags")).HasTagExact(BFGameplayTags::State_Dead));
		if (Entry.bBuffered)
		{
			TestTrue(FString::Printf(TEXT("%s input waits during the hit reaction"), Entry.ClassName), Ability->InputBufferBlockingTags.HasTagExact(BFGameplayTags::State_HitReact));
		}
	}
	return true;
}

bool FBFPlayerHitTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionTestData;
	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	const float HPBefore = Fixture.HP();
	TestTrue(TEXT("The player starts with HP"), HPBefore > 0.f);
	const int32 Hits = Fixture.HitFrom(FromFront);
	TestEqual(TEXT("The HitDetection sweep hits the player once"), Hits, 1);
	TestEqual(TEXT("The player is the Event.Hit target"), Fixture.Attacker->LastHitTarget.Get(), static_cast<AActor*>(Fixture.Player));
	TestTrue(TEXT("Event.Hit carries the hit bone"), !Fixture.Attacker->LastHitBoneName.IsNone());
	AddInfo(FString::Printf(TEXT("Hit bone %s"), *Fixture.Attacker->LastHitBoneName.ToString()));
	TestEqual(TEXT("HP drops by the damage formula"), Fixture.HP(), HPBefore - Fixture.ExpectedDamage(HitAttackPower), 0.01f);
	TestEqual(TEXT("The hit starts the hit reaction"), Fixture.Count(HitReactionClassName), 1);
	TestTrue(TEXT("State.HitReact is on"), Fixture.Has(BFGameplayTags::State_HitReact));

	Fixture.Attacker->SweepStart = Fixture.Player->GetActorLocation() + FVector(0.f, 0.f, 500.f) - Fixture.Attacker->GetActorLocation();
	Fixture.Attacker->SweepEnd = Fixture.Attacker->SweepStart;
	TestEqual(TEXT("A sweep above the player misses"), Fixture.Attacker->FireSweep(), 0);
	return true;
}

bool FBFHitReactionBlockingTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionTestData;
	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	Fixture.HitFrom(FromFront);
	UAnimMontage* Montage = Fixture.ActiveMontage();
	if (!TestNotNull(TEXT("A hit reaction montage plays"), Montage))
	{
		return false;
	}

	const float DodgeCancelSeconds = FindWindow(*Montage, BFGameplayTags::State_CancelWindow_Dodge).Start;
	const float LateCancelSeconds = FindWindow(*Montage, BFGameplayTags::State_CancelWindow_Attack).Start;
	TestTrue(TEXT("The dodge window opens before the attack window"), DodgeCancelSeconds < LateCancelSeconds);

	Fixture.Tick();
	FGameplayAbilitySpec* DodgeSpec = nullptr;
	FGameplayAbilitySpec* AttackSpec = nullptr;
	FGameplayAbilitySpec* SprintSpec = nullptr;
	for (FGameplayAbilitySpec& Spec : Fixture.ASC->GetActivatableAbilities())
	{
		const FString Name = Spec.Ability ? Spec.Ability->GetClass()->GetName() : FString();
		DodgeSpec = Name == DodgeRollClassName ? &Spec : DodgeSpec;
		AttackSpec = Name == LightAttackClassName ? &Spec : AttackSpec;
		SprintSpec = Name == TEXT("GA_Player_Sprint_C") ? &Spec : SprintSpec;
	}
	if (!TestNotNull(TEXT("The roll is granted"), DodgeSpec) || !TestNotNull(TEXT("Light Attack is granted"), AttackSpec) || !TestNotNull(TEXT("Sprint is granted"), SprintSpec))
	{
		return false;
	}
	const FGameplayAbilitySpecHandle Dodge = DodgeSpec->Handle;
	const FGameplayAbilitySpecHandle Attack = AttackSpec->Handle;
	const FGameplayAbilitySpecHandle Sprint = SprintSpec->Handle;
	TestFalse(TEXT("A roll does not start at the start of the hit reaction"), Fixture.ASC->TryActivateAbility(Dodge));
	TestFalse(TEXT("An attack does not start at the start of the hit reaction"), Fixture.ASC->TryActivateAbility(Attack));
	TestFalse(TEXT("Sprint does not start at the start of the hit reaction"), Fixture.ASC->TryActivateAbility(Sprint));

	const float DodgeOpen = Fixture.AdvanceUntilTag(BFGameplayTags::State_CancelWindow_Dodge, Montage, 2.0);
	TestEqual(TEXT("The dodge cancel window opens where the montage has it"), DodgeOpen, DodgeCancelSeconds, FrameTolerance);
	AddInfo(FString::Printf(TEXT("Dodge cancel window opened at montage %.4f s, world %.4f s"), DodgeOpen, Fixture.Now()));
	TestFalse(TEXT("An attack does not start in the dodge window"), Fixture.ASC->TryActivateAbility(Attack));
	TestFalse(TEXT("Sprint does not start in the dodge window"), Fixture.ASC->TryActivateAbility(Sprint));

	const float LateOpen = Fixture.AdvanceUntilTag(BFGameplayTags::State_CancelWindow_Attack, Montage, 2.0);
	TestEqual(TEXT("The attack cancel window opens where the montage has it"), LateOpen, LateCancelSeconds, FrameTolerance);
	TestTrue(TEXT("The move cancel window opens with it"), Fixture.Has(BFGameplayTags::State_CancelWindow_Move));
	AddInfo(FString::Printf(TEXT("Attack and move cancel windows opened at montage %.4f s, world %.4f s"), LateOpen, Fixture.Now()));
	TestTrue(TEXT("Sprint starts in the move window"), Fixture.ASC->TryActivateAbility(Sprint));
	TestFalse(TEXT("Sprint ends the hit reaction"), Fixture.Has(BFGameplayTags::State_HitReact));

	FFixture EndFixture;
	if (!EndFixture.Spawn(*this))
	{
		return false;
	}
	EndFixture.HitFrom(FromFront);
	EndFixture.AdvanceTo(1.5);
	TestFalse(TEXT("The hit reaction ends with its montage"), EndFixture.Has(BFGameplayTags::State_HitReact));
	TestFalse(TEXT("No cancel window is left after it ends"), EndFixture.Has(BFGameplayTags::State_CancelWindow));
	TestFalse(TEXT("No input window is left after it ends"), EndFixture.Has(BFGameplayTags::State_InputWindow));
	return true;
}

bool FBFHitReactionInputTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionTestData;
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.PressInFrame(BFGameplayTags::InputTag_Attack_Light);
		Fixture.AdvanceTo(0.1);
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		TestTrue(TEXT("A roll pressed during an attack is held"), Fixture.ASC->GetBufferedInput().IsSet());
		Fixture.HitFrom(FromFront);
		TestFalse(TEXT("The hit clears the input held before it"), Fixture.ASC->GetBufferedInput().IsSet());
		Fixture.AdvanceTo(1.5);
		TestEqual(TEXT("The roll pressed before the hit never starts"), Fixture.Count(DodgeRollClassName), 0);
	}
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.HitFrom(FromFront);
		Fixture.AdvanceTo(0.1);
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		TestTrue(TEXT("A roll pressed during the first hit reaction is held"), Fixture.ASC->GetBufferedInput().IsSet());
		Fixture.AdvanceTo(0.3);
		Fixture.HitFrom(FromFront);
		TestFalse(TEXT("A second hit clears the roll held before it"), Fixture.ASC->GetBufferedInput().IsSet());
		Fixture.AdvanceTo(1.5);
		TestEqual(TEXT("The roll held before the second hit never starts"), Fixture.Count(DodgeRollClassName), 0);
	}
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.HitFrom(FromFront);
		UAnimMontage* Montage = Fixture.ActiveMontage();
		Fixture.AdvanceTo(0.1);
		Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		TestEqual(TEXT("A roll pressed after the hit does not start at once"), Fixture.Count(DodgeRollClassName), 0);
		float PositionAtStart = -1.f;
		while (Fixture.Count(DodgeRollClassName) == 0 && Fixture.Now() < 1.5)
		{
			PositionAtStart = Fixture.MontagePosition(Montage);
			Fixture.Tick();
		}
		if (TestEqual(TEXT("The roll pressed after the hit starts"), Fixture.Count(DodgeRollClassName), 1))
		{
			const float Opens = FindWindow(*Montage, BFGameplayTags::State_CancelWindow_Dodge).Start;
			TestTrue(TEXT("It starts when the dodge cancel window opens"), FMath::IsWithinInclusive(PositionAtStart + TickSeconds, Opens - WindowTolerance, Opens + BufferedStartTolerance));
			AddInfo(FString::Printf(TEXT("Roll pressed at 0.1 s started after montage %.4f s"), PositionAtStart));
		}
	}
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.HitFrom(FromFront);
		UAnimMontage* Montage = Fixture.ActiveMontage();
		Fixture.AdvanceUntilTag(BFGameplayTags::State_CancelWindow_Dodge, Montage, 2.0);
		Fixture.Press(BFGameplayTags::InputTag_Attack_Light);
		TestEqual(TEXT("An attack pressed in the dodge window does not start at once"), Fixture.Count(LightAttackClassName), 0);
		float PositionAtStart = -1.f;
		while (Fixture.Count(LightAttackClassName) == 0 && Fixture.Now() < 1.5)
		{
			PositionAtStart = Fixture.MontagePosition(Montage);
			Fixture.Tick();
		}
		if (TestEqual(TEXT("The attack pressed after the hit starts"), Fixture.Count(LightAttackClassName), 1))
		{
			const float Opens = FindWindow(*Montage, BFGameplayTags::State_CancelWindow_Attack).Start;
			TestTrue(TEXT("It starts when the attack cancel window opens"), FMath::IsWithinInclusive(PositionAtStart + TickSeconds, Opens - WindowTolerance, Opens + BufferedStartTolerance));
			AddInfo(FString::Printf(TEXT("Attack pressed in the dodge window started after montage %.4f s"), PositionAtStart));
		}
	}
	return true;
}

bool FBFHitReactionCancelsActionsTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionTestData;
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.PressInFrame(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		Fixture.AdvanceTo(RollIFramesEndSeconds + 0.1);
		TestFalse(TEXT("The roll's I-Frames are over"), Fixture.Has(BFGameplayTags::State_IFrames));
		TestTrue(TEXT("The roll is still in recovery"), Fixture.Has(BFGameplayTags::State_Dodge));
		const float HPBefore = Fixture.HP();
		Fixture.HitFrom(FromFront);
		TestTrue(TEXT("A hit in roll recovery takes damage"), Fixture.HP() < HPBefore);
		TestFalse(TEXT("A hit in roll recovery ends the roll"), Fixture.Has(BFGameplayTags::State_Dodge));
		TestTrue(TEXT("A hit in roll recovery starts the hit reaction"), Fixture.Has(BFGameplayTags::State_HitReact));
		TestFalse(TEXT("The roll's cancel windows do not stay open"), Fixture.Has(BFGameplayTags::State_CancelWindow_Dodge) || Fixture.Has(BFGameplayTags::State_CancelWindow_Attack));
	}
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.PressInFrame(BFGameplayTags::InputTag_Attack_Light);
		Fixture.AdvanceTo(0.2);
		TestTrue(TEXT("The attack is in progress"), Fixture.Has(BFGameplayTags::State_Attack));
		Fixture.HitFrom(FromFront);
		TestFalse(TEXT("A hit ends the attack"), Fixture.Has(BFGameplayTags::State_Attack));
		TestFalse(TEXT("A hit closes the attack's hit window"), Fixture.Has(BFGameplayTags::State_HitWindow));
		TestTrue(TEXT("A hit during the attack starts the hit reaction"), Fixture.Has(BFGameplayTags::State_HitReact));
	}
	return true;
}

bool FBFHitReactionRestartTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionTestData;
	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	Fixture.HitFrom(FromFront);
	UAnimMontage* Montage = Fixture.ActiveMontage();
	Fixture.AdvanceUntilTag(BFGameplayTags::State_CancelWindow_Dodge, Montage, 2.0);
	Fixture.Tick();
	Fixture.Tick();
	const float PositionBefore = Fixture.MontagePosition(Montage);
	const float DodgeCancelSeconds = FindWindow(*Montage, BFGameplayTags::State_CancelWindow_Dodge).Start;
	TestTrue(TEXT("The first hit reaction is past the opening of its dodge window"), PositionBefore > DodgeCancelSeconds);
	Fixture.HitFrom(FromFront);
	TestEqual(TEXT("The second hit starts the hit reaction again"), Fixture.Count(HitReactionClassName), 2);
	TestTrue(TEXT("State.HitReact stays on"), Fixture.Has(BFGameplayTags::State_HitReact));
	TestEqual(TEXT("One State.HitReact is held"), Fixture.ASC->GetTagCount(BFGameplayTags::State_HitReact), 1);
	TestFalse(TEXT("The second hit closes the dodge window again"), Fixture.Has(BFGameplayTags::State_CancelWindow_Dodge));
	UAnimMontage* Restarted = Fixture.ActiveMontage();
	TestEqual(TEXT("The montage starts from its beginning"), Fixture.MontagePosition(Restarted), 0.f, FrameTolerance);
	const float ReopenAt = Fixture.AdvanceUntilTag(BFGameplayTags::State_CancelWindow_Dodge, Restarted, 3.0);
	TestEqual(TEXT("The dodge window opens again at its place in the restarted montage"), ReopenAt, DodgeCancelSeconds, FrameTolerance);
	return true;
}

bool FBFHitAndDodgeSameFrameTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionTestData;
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		const float HPBefore = Fixture.HP();
		const float StaminaBefore = Fixture.Stamina();
		Fixture.AimFrom(FromFront);
		Fixture.PrePhysicsTick.Action = [&Fixture]() { Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll); };
		Fixture.PostPhysicsTick.Action = [&Fixture]() { Fixture.Attacker->FireSweep(); };
		Fixture.Tick();
		TestEqual(TEXT("Same frame: the sweep hits the player"), Fixture.Attacker->HitEventCount, 1);
		TestEqual(TEXT("Same frame: the roll starts"), Fixture.Count(DodgeRollClassName), 1);
		TestEqual(TEXT("Same frame: the roll spends Stamina once"), Fixture.StaminaSpends, 1);
		TestTrue(TEXT("Same frame: Stamina dropped"), Fixture.Stamina() < StaminaBefore);
		TestEqual(TEXT("Same frame: the hit does no damage"), Fixture.HP(), HPBefore);
		TestEqual(TEXT("Same frame: there is no hit reaction"), Fixture.Count(HitReactionClassName), 0);

		Fixture.AdvanceTo(0.2);
		TestTrue(TEXT("Mid-roll: the roll has I-Frames"), Fixture.Has(BFGameplayTags::State_IFrames));
		TestEqual(TEXT("Mid-roll: the sweep still hits the player"), Fixture.HitFrom(FromFront), 1);
		TestTrue(TEXT("Mid-roll: the hit is negated"), Fixture.Attacker->bLastHitNegated);
		TestEqual(TEXT("Mid-roll: HP is untouched"), Fixture.HP(), HPBefore);
		TestEqual(TEXT("Mid-roll: there is no hit reaction"), Fixture.Count(HitReactionClassName), 0);
		TestTrue(TEXT("Mid-roll: the roll goes on"), Fixture.Has(BFGameplayTags::State_Dodge));
	}
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		const float StaminaBefore = Fixture.Stamina();
		Fixture.HitInFrame(FromFront);
		Fixture.PressInFrame(BFGameplayTags::InputTag_Dodge_DodgeRoll);
		TestEqual(TEXT("Hit first: the hit reaction starts"), Fixture.Count(HitReactionClassName), 1);
		TestEqual(TEXT("Hit first: the roll does not start"), Fixture.Count(DodgeRollClassName), 0);
		Fixture.AdvanceTo(0.4);
		TestEqual(TEXT("Hit first: no roll before the dodge window"), Fixture.Count(DodgeRollClassName), 0);
		TestEqual(TEXT("Hit first: no Stamina is spent while the roll has not started"), Fixture.StaminaSpends, 0);
		TestEqual(TEXT("Hit first: Stamina is unchanged"), Fixture.Stamina(), StaminaBefore);
	}
	return true;
}

bool FBFPlayerDeathTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionTestData;
	FFixture Fixture;
	if (!Fixture.Spawn(*this, LethalAttackPower))
	{
		return false;
	}
	Fixture.HitFrom(FromFront);
	TestEqual(TEXT("A lethal hit leaves 0 HP"), Fixture.HP(), 0.f);
	TestTrue(TEXT("State.Dead is on"), Fixture.Has(BFGameplayTags::State_Dead));
	TestEqual(TEXT("Death starts once"), Fixture.Count(DeathClassName), 1);
	TestEqual(TEXT("A lethal hit starts no hit reaction"), Fixture.Count(HitReactionClassName), 0);
	TestEqual(TEXT("The death montage plays"), GetNameSafe(Fixture.ActiveMontage()), FString(TEXT("AM_Player_Death")));

	const int32 ActivationsBefore = Fixture.Activations.Num();
	Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	Fixture.Press(BFGameplayTags::InputTag_Dodge_Backstep);
	Fixture.Press(BFGameplayTags::InputTag_Attack_Light);
	Fixture.Press(BFGameplayTags::InputTag_Dodge_Sprint);
	TestFalse(TEXT("Dead input is not held"), Fixture.ASC->GetBufferedInput().IsSet());
	Fixture.AdvanceTo(0.5);
	TestEqual(TEXT("Input starts no ability after death"), Fixture.Activations.Num(), ActivationsBefore);

	Fixture.HitFrom(FromBack);
	TestEqual(TEXT("More hits start no hit reaction"), Fixture.Count(HitReactionClassName), 0);
	TestEqual(TEXT("More hits start no second death"), Fixture.Count(DeathClassName), 1);
	TestEqual(TEXT("HP stays 0"), Fixture.HP(), 0.f);

	Fixture.AdvanceTo(LyingCheckSeconds);
	TestTrue(TEXT("The death montage holds its last pose"), Fixture.IsActive(DeathClassName) && GetNameSafe(Fixture.ActiveMontage()) == TEXT("AM_Player_Death"));
	TestTrue(TEXT("State.Dead stays on while lying"), Fixture.Has(BFGameplayTags::State_Dead));
	return true;
}

bool FBFPlayerDeadProneTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionTestData;
	FFixture Fixture;
	if (!Fixture.Spawn(*this, LethalAttackPower))
	{
		return false;
	}
	const float FeetZ = Fixture.Player->GetActorLocation().Z - Fixture.Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const auto SweepAt = [&Fixture, FeetZ](float Height, float Radius)
	{
		const FVector Center = Fixture.Player->GetActorLocation();
		const FVector AttackerLocation = Center + FromRight * AttackerDistance;
		Fixture.Attacker->SetActorLocation(AttackerLocation);
		Fixture.Attacker->Radius = Radius;
		const FVector Low(Center.X, Center.Y, FeetZ + Height);
		Fixture.Attacker->SweepStart = Low - FVector(120.f, 0.f, 0.f) - AttackerLocation;
		Fixture.Attacker->SweepEnd = Low + FVector(120.f, 0.f, 0.f) - AttackerLocation;
		return Fixture.Attacker->FireSweep();
	};

	TestEqual(TEXT("Standing: a sweep 60-100 cm above the feet hits"), SweepAt(80.f, 20.f), 1);
	TestTrue(TEXT("The standing hit kills"), Fixture.Has(BFGameplayTags::State_Dead));
	Fixture.AdvanceTo(LyingCheckSeconds);
	const int32 HighHits = SweepAt(80.f, 20.f);
	const int32 LowHits = SweepAt(15.f, 12.f);
	AddInfo(FString::Printf(TEXT("Lying: high sweep hits %d, low sweep hits %d"), HighHits, LowHits));
	TestEqual(TEXT("Lying: a sweep 60-100 cm above the feet passes over the body"), HighHits, 0);
	TestEqual(TEXT("Lying: a sweep 3-27 cm above the feet hits the body"), LowHits, 1);
	return true;
}

bool FBFPlayerRespawnTest::RunTest(const FString& Parameters)
{
	using namespace BFHitReactionTestData;
	FFixture Fixture;
	if (!Fixture.Spawn(*this, LethalAttackPower))
	{
		return false;
	}
	UBFFightFlowSubsystem* FightFlow = Fixture.World.Get()->GetSubsystem<UBFFightFlowSubsystem>();
	APlayerController* Controller = Fixture.World.Spawn<APlayerController>();
	if (!TestNotNull(TEXT("The world has a fight flow"), FightFlow) || !TestNotNull(TEXT("The player controller spawns"), Controller))
	{
		return false;
	}
	const FVector Start = Fixture.Player->GetActorLocation();
	Fixture.Player->SetActorLocation(Start + FVector(300.f, 200.f, 0.f));
	Fixture.HitFrom(FromFront);
	const double DiedAt = Fixture.Now();
	if (!TestTrue(TEXT("The player is dead"), Fixture.Has(BFGameplayTags::State_Dead)))
	{
		return false;
	}
	const UClass* DeathClass = LoadClass<UBFDeathAbility>(nullptr, *AbilityClassPath(DeathClassName));
	const UBFDeathAbility* Death = DeathClass ? GetDefault<UBFDeathAbility>(DeathClass) : nullptr;
	const UBFDamageReactionSettings* Settings = Fixture.Player->DamageReactionSettings;
	const TOptional<float> RestPosition = Death ? FindRestPosition(*Death) : TOptional<float>();
	if (!TestTrue(TEXT("The death montage has its rest notify"), RestPosition.IsSet()) || !TestNotNull(TEXT("The player has its damage reaction settings"), Settings))
	{
		return false;
	}
	const FBFDeathSequence Expected = BFDeathRules::MakeDeathSequence(BFDeathRules::GetRestSeconds(*RestPosition, Death->DeathMontage->RateScale), Settings->LieSeconds,
		Settings->DissolveSeconds);
	TestTrue(TEXT("The dissolve ends well before the watch does"), Expected.DissolveEndSeconds + 1.f < DeadWatchSeconds);
	Fixture.AdvanceTo(DiedAt + Expected.DissolveStartSeconds - 0.1);
	TestEqual(TEXT("Before the dissolve the body shows its own materials"), BFTestDissolve::GetLowestAmount(*Fixture.Player), 0.f);
	Fixture.AdvanceTo(DiedAt + Expected.DissolveEndSeconds + 0.1);
	TestEqual(TEXT("The body is gone after rest, lying and dissolve"), BFTestDissolve::GetLowestAmount(*Fixture.Player), 1.f);

	// Spec Q-025 AC1: nothing stands the player up on its own, and the body does not come back.
	const FVector RestSpot = Fixture.Player->GetActorLocation();
	bool bStayedDead = true;
	float LowestAmount = 1.f;
	while (Fixture.Now() < DiedAt + DeadWatchSeconds)
	{
		Fixture.Tick();
		bStayedDead &= Fixture.Has(BFGameplayTags::State_Dead) && Fixture.HP() == 0.f;
		LowestAmount = FMath::Min(LowestAmount, BFTestDissolve::GetLowestAmount(*Fixture.Player));
	}
	TestTrue(TEXT("The player stays dead until it is told to retry"), bStayedDead);
	TestEqual(TEXT("The body stays gone until the retry"), LowestAmount, 1.f);
	TestEqual(TEXT("No retry starts on its own"), FightFlow->GetRetryCount(), 0);
	TestTrue(TEXT("The body stays where it died"), FVector::Dist2D(Fixture.Player->GetActorLocation(), RestSpot) < 1.f);

	Controller->SetAsLocalPlayerController();
	Controller->Possess(Fixture.Player);
	FightFlow->StartRetry();
	TestEqual(TEXT("The retry counts 1"), FightFlow->GetRetryCount(), 1);
	TestEqual(TEXT("The retry shows the body's own materials again"), BFTestDissolve::GetLowestAmount(*Fixture.Player), 0.f);
	TestFalse(TEXT("State.Dead is off"), Fixture.Has(BFGameplayTags::State_Dead));
	TestFalse(TEXT("No cancel window is left"), Fixture.Has(BFGameplayTags::State_CancelWindow));
	TestFalse(TEXT("No input window is left"), Fixture.Has(BFGameplayTags::State_InputWindow));
	TestFalse(TEXT("No hit reaction is left"), Fixture.Has(BFGameplayTags::State_HitReact));
	TestFalse(TEXT("No I-Frames are left"), Fixture.Has(BFGameplayTags::State_IFrames));
	TestFalse(TEXT("No attack state is left"), Fixture.Has(BFGameplayTags::State_Attack) || Fixture.Has(BFGameplayTags::State_HitWindow));
	TestFalse(TEXT("No dodge state is left"), Fixture.Has(BFGameplayTags::State_Dodge));
	int32 ActiveAbilities = 0;
	for (const FGameplayAbilitySpec& Spec : Fixture.ASC->GetActivatableAbilities())
	{
		ActiveAbilities += Spec.IsActive() ? 1 : 0;
	}
	TestEqual(TEXT("No ability is active"), ActiveAbilities, 0);
	TestEqual(TEXT("HP is full"), Fixture.HP(), Fixture.MaxHP());
	TestEqual(TEXT("Stamina is full"), Fixture.Stamina(), Fixture.MaxStamina());
	TestTrue(TEXT("The player is back at the start"), FVector::Dist2D(Fixture.Player->GetActorLocation(), Start) < 1.f);
	TestFalse(TEXT("No montage plays"), Fixture.ActiveMontage() != nullptr);

	const int32 RollsBefore = Fixture.Count(DodgeRollClassName);
	Fixture.PressInFrame(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	TestEqual(TEXT("A roll starts after the respawn"), Fixture.Count(DodgeRollClassName), RollsBefore + 1);
	Fixture.AdvanceTo(Fixture.Now() + 1.5);
	Fixture.PressInFrame(BFGameplayTags::InputTag_Attack_Light);
	TestEqual(TEXT("An attack starts after the respawn"), Fixture.Count(LightAttackClassName), 1);
	return true;
}

#endif
