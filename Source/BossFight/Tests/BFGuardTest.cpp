#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFAnimNotifyState_GrantTag.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFGuardAbility.h"
#include "AbilitySystem/BFGuardBreakAbility.h"
#include "AbilitySystem/BFGuardHitAbility.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Character/BFDamageReactionSettings.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageRules.h"
#include "Combat/BFShieldDefinition.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Level.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "Tests/BFTestAttackRules.h"
#include "Tests/BFTestHitSweepActor.h"
#include "Tests/BFTestMontageWindows.h"
#include "Tests/BFTestStaminaCheat.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardDataTest, "BossFight.Guard.Data",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardHoldTest, "BossFight.Guard.HoldAndRelease",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardBlockedByActionsTest, "BossFight.Guard.BlockedByActions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardFrontHitTest, "BossFight.Guard.FrontHitIsBlocked",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardBackHitTest, "BossFight.Guard.BackHitIsNotBlocked",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardIFramesTest, "BossFight.Guard.IFramesBeforeGuard",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardWaivedTest, "BossFight.Guard.WaivedCost",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardLargeHitTest, "BossFight.Guard.LargeGuardHit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardBreakTest, "BossFight.Guard.GuardBreak",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardGradeHitTest, "BossFight.Guard.GradeGuardHit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardBreakOverflowTest, "BossFight.Guard.GuardBreakOverflow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardStaminaFloorTest, "BossFight.Guard.StaminaFloor",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardBlockAtZeroTest, "BossFight.Guard.BlockAtZeroStamina",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardBreakHitTest, "BossFight.Guard.HitDuringGuardBreak",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardRegenTest, "BossFight.Guard.StaminaRegen",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardMashRegenTest, "BossFight.Guard.MashDoesNotRegenFaster",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFGuardTestData
{
	using BFTestMontageWindows::FBFTestMontageWindow;
	using BFTestMontageWindows::ReadGrantTagWindows;

	const TCHAR* PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* DamageEffectClassPath = TEXT("/Game/_BossFight/Shared/GE_Damage.GE_Damage_C");
	const TCHAR* AbilityFolder = TEXT("/Game/_BossFight/Player/Abilities");
	const TCHAR* AnimationFolder = TEXT("/Game/_BossFight/Player/Animation");
	const TCHAR* DamageReactionPath = TEXT("/Game/_BossFight/Player/Data/DA_DamageReaction.DA_DamageReaction");
	const TCHAR* ShieldPath = TEXT("/Game/_BossFight/Player/Data/DA_Player_Shield.DA_Player_Shield");
	const TCHAR* GuardRegenPath = TEXT("/Game/_BossFight/Player/Data/GE_Player_StaminaRegenGuard.GE_Player_StaminaRegenGuard_C");
	const TCHAR* RegenPath = TEXT("/Game/_BossFight/Player/Data/GE_Player_StaminaRegen.GE_Player_StaminaRegen_C");
	const TCHAR* GuardClassName = TEXT("GA_Player_Guard_C");
	const TCHAR* GuardHitClassName = TEXT("GA_Player_GuardHit_C");
	const TCHAR* GuardBreakClassName = TEXT("GA_Player_GuardBreak_C");
	const TCHAR* HitReactionClassName = TEXT("GA_Player_HitReaction_C");
	const TCHAR* LightAttackClassName = TEXT("GA_Player_AttackLight_C");

	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float FrameTolerance = TickSeconds + 0.001f;
	constexpr float WindowTolerance = 0.002f;
	constexpr float GuardCost = BFTestAttackRules::GuardStaminaCost;
	constexpr float ShieldNegation = 0.8f;
	constexpr float GuardHalfAngle = 90.f;
	constexpr float GuardStaminaFloorScale = 1.f;
	constexpr float RegenDelaySeconds = 1.0f;
	constexpr float GuardBreakDodgeSeconds = 1.5f;
	constexpr float GuardBreakSeconds = 2.0f;
	constexpr float RegenPerSecond = 45.f;
	constexpr float GuardRegenScale = 0.5f;

	FString AbilityClassPath(const TCHAR* Name)
	{
		const FString Asset = FString(Name).LeftChop(2);
		return FString::Printf(TEXT("%s/%s.%s"), AbilityFolder, *Asset, Name);
	}

	template<typename T>
	T* LoadAnimation(const TCHAR* Name)
	{
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s/%s.%s"), AnimationFolder, Name, Name));
	}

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

		virtual FString DiagnosticMessage() override { return TEXT("BFGuardTest action"); }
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
			Attack->GuardStaminaCost = GuardCost;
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
			return Test.TestFalse(TEXT("The cheat is off for the test"), ASC->IsStaminaCostWaived());
		}

		double Now() const { return World.Get()->GetTimeSeconds() - StartSeconds; }

		void Tick()
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
		}

		void AdvanceFor(double Seconds)
		{
			const double End = Now() + Seconds;
			while (Now() + TickSeconds * 0.5 < End)
			{
				Tick();
			}
		}

		void RaiseGuard() const { ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Guard); }
		void LowerGuard() const { ASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Guard); }

		void Press(const FGameplayTag& InputTag) const
		{
			ASC->AbilityInputTagPressed(InputTag);
			ASC->AbilityInputTagReleased(InputTag);
		}

		void AimFrom(const FVector& Direction) const
		{
			const FVector AttackerLocation = Player->GetActorLocation() + Direction * BFTestAttackRules::AttackerDistance;
			Attacker->SetActorLocation(AttackerLocation);
			Attacker->SweepStart = ABFTestHitSweepActor::GetChestPoint(*Player) - AttackerLocation;
			Attacker->SweepEnd = Attacker->SweepStart;
		}

		void HitInFrame(const FVector& Direction)
		{
			AimFrom(Direction);
			PostPhysicsTick.Action = [this]() { Attacker->FireSweep(); };
			Tick();
		}

		float HP() const { return ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()); }
		float Stamina() const { return ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetStaminaAttribute()); }
		void SetStamina(float Value) const { ASC->SetNumericAttributeBase(UBFPlayerAttributeSet::GetStaminaAttribute(), Value); }
		bool Has(const FGameplayTag& Tag) const { return ASC->HasMatchingGameplayTag(Tag); }

		float UnguardedDamage() const
		{
			return BFDamageRules::CalculatePhysicalDamage(Attacker->AttackPower, Attack->AttackMultiplier,
				ASC->GetNumericAttribute(UBFCombatAttributeSet::GetDamageNegationPhysicalAttribute()));
		}

		float GuardedDamage() const
		{
			return BFDamageRules::CalculateGuardedPhysicalDamage(Attacker->AttackPower, Attack->AttackMultiplier,
				ASC->GetNumericAttribute(UBFCombatAttributeSet::GetDamageNegationPhysicalAttribute()),
				ASC->GetNumericAttribute(UBFCombatAttributeSet::GetGuardedDamageNegationPhysicalAttribute()));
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

		bool RaiseGuardAndWait(FAutomationTestBase& Test)
		{
			RaiseGuard();
			Tick();
			return Test.TestTrue(TEXT("The guard is raised"), Has(BFGameplayTags::State_Guard));
		}
	};

	const FVector FromFront(1.f, 0.f, 0.f);
	const FVector FromBack(-1.f, 0.f, 0.f);
	const FVector FromRight(0.f, 1.f, 0.f);

}

bool FBFGuardDataTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	const UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerClassPath);
	const UClass* GuardClass = LoadClass<UBFGuardAbility>(nullptr, *AbilityClassPath(GuardClassName));
	const UClass* GuardHitClass = LoadClass<UBFGuardHitAbility>(nullptr, *AbilityClassPath(GuardHitClassName));
	const UClass* GuardBreakClass = LoadClass<UBFGuardBreakAbility>(nullptr, *AbilityClassPath(GuardBreakClassName));
	if (!TestNotNull(TEXT("BP_PlayerCharacter loads"), PlayerClass) || !TestNotNull(TEXT("GA_Player_Guard loads"), GuardClass)
		|| !TestNotNull(TEXT("GA_Player_GuardHit loads"), GuardHitClass) || !TestNotNull(TEXT("GA_Player_GuardBreak loads"), GuardBreakClass))
	{
		return false;
	}

	const ABFPlayerCharacter* PlayerDefaults = GetDefault<ABFPlayerCharacter>(PlayerClass);
	bool bGuardGranted = false;
	bool bGuardHitGranted = false;
	bool bGuardBreakGranted = false;
	for (const FBFAbilityGrant& Grant : PlayerDefaults->StartupAbilities)
	{
		bGuardGranted |= Grant.Ability.Get() == GuardClass && Grant.InputTag == BFGameplayTags::InputTag_Guard;
		bGuardHitGranted |= Grant.Ability.Get() == GuardHitClass;
		bGuardBreakGranted |= Grant.Ability.Get() == GuardBreakClass;
	}
	TestTrue(TEXT("The guard is granted on InputTag.Guard"), bGuardGranted);
	TestTrue(TEXT("The guard hit is granted"), bGuardHitGranted);
	TestTrue(TEXT("Guard Break is granted"), bGuardBreakGranted);
	TestTrue(TEXT("Regen hold tags include the guard hit"), PlayerDefaults->StaminaRegenHoldTags.HasTagExact(BFGameplayTags::State_GuardHit));
	TestFalse(TEXT("Guard Break does not hold the regen"), PlayerDefaults->StaminaRegenHoldTags.HasTagExact(BFGameplayTags::State_GuardBreak));
	TestNotNull(TEXT("The player has a guard cost effect"), PlayerDefaults->GuardCostEffect.Get());

	const UBFShieldDefinition* Shield = LoadObject<UBFShieldDefinition>(nullptr, ShieldPath);
	if (TestNotNull(TEXT("DA_Player_Shield loads"), Shield))
	{
		TestEqual(TEXT("The shield takes 80 percent of physical damage when blocking"), Shield->GuardedDamageNegationPhysical, ShieldNegation);
		TestTrue(TEXT("The player uses DA_Player_Shield"), PlayerDefaults->ShieldDefinition.Get() == Shield);
	}
	const UBFDamageReactionSettings* Reaction = LoadObject<UBFDamageReactionSettings>(nullptr, DamageReactionPath);
	if (TestNotNull(TEXT("DA_DamageReaction loads"), Reaction))
	{
		TestEqual(TEXT("The guard covers 90 degrees to each side"), Reaction->GuardHalfAngle, GuardHalfAngle);
		TestEqual(TEXT("A blocked hit can take Stamina down to -MaxStamina"), Reaction->GuardStaminaFloorScale, GuardStaminaFloorScale);
	}

	const UBFGuardHitAbility* GuardHit = GetDefault<UBFGuardHitAbility>(GuardHitClass);
	const TObjectPtr<UAnimMontage>* Small = GuardHit->GuardHitMontages.Find(EBFGuardHitSize::Small);
	const TObjectPtr<UAnimMontage>* Large = GuardHit->GuardHitMontages.Find(EBFGuardHitSize::Large);
	TestTrue(TEXT("The small guard hit plays AM_Player_GuardHit_Small"), Small && *Small && (*Small)->GetName() == TEXT("AM_Player_GuardHit_Small"));
	TestTrue(TEXT("The large guard hit plays AM_Player_GuardHit_Large"), Large && *Large && (*Large)->GetName() == TEXT("AM_Player_GuardHit_Large"));
	if (Large && *Large)
	{
		TestTrue(TEXT("The large guard hit has root motion"), (*Large)->HasRootMotion());
	}

	const UBFGuardBreakAbility* GuardBreak = GetDefault<UBFGuardBreakAbility>(GuardBreakClass);
	if (TestNotNull(TEXT("The Guard Break montage is set"), GuardBreak->GuardBreakMontage.Get()))
	{
		const UAnimMontage* Montage = GuardBreak->GuardBreakMontage;
		TestEqual(TEXT("Guard Break lasts 2.0 s"), Montage->GetPlayLength(), GuardBreakSeconds, 0.01f);
		TestEqual(TEXT("Guard Break blends out from its end"), Montage->BlendOutTriggerTime, 0.f);
		const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows = ReadGrantTagWindows(*Montage);
		const TArray<FBFTestMontageWindow>* Dodge = Windows.Find(BFGameplayTags::State_CancelWindow_Dodge);
		if (TestEqual(TEXT("Guard Break has one dodge window"), Dodge ? Dodge->Num() : 0, 1))
		{
			TestEqual(TEXT("The dodge window opens at 1.5 s"), (*Dodge)[0].Start, GuardBreakDodgeSeconds, WindowTolerance);
		}
		TestFalse(TEXT("Guard Break has no attack window"), Windows.Contains(BFGameplayTags::State_CancelWindow_Attack));
		TestFalse(TEXT("Guard Break has no move window"), Windows.Contains(BFGameplayTags::State_CancelWindow_Move));
	}

	for (const TCHAR* Clip : { TEXT("AS_Player_Guard_Begin"), TEXT("AS_Player_Guard_Idle"), TEXT("AS_Player_Guard_End") })
	{
		const UAnimSequence* Sequence = LoadAnimation<UAnimSequence>(Clip);
		if (TestNotNull(FString::Printf(TEXT("%s loads"), Clip), Sequence))
		{
			TestFalse(FString::Printf(TEXT("%s has root motion off for the upper body layer"), Clip), Sequence->bEnableRootMotion);
		}
	}

	for (const TCHAR* MontageName : { TEXT("AM_Player_AttackLight_1"), TEXT("AM_Player_AttackLight_2"), TEXT("AM_Player_AttackLight_3"), TEXT("AM_Player_DodgeRoll_F"),
		TEXT("AM_Player_DodgeRoll_L"), TEXT("AM_Player_DodgeRoll_R"), TEXT("AM_Player_DodgeRoll_BL"), TEXT("AM_Player_DodgeRoll_BR"), TEXT("AM_Player_Backstep") })
	{
		const UAnimMontage* Montage = LoadAnimation<UAnimMontage>(MontageName);
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), MontageName), Montage))
		{
			continue;
		}
		const TMap<FGameplayTag, TArray<FBFTestMontageWindow>> Windows = ReadGrantTagWindows(*Montage);
		const TArray<FBFTestMontageWindow>* Move = Windows.Find(BFGameplayTags::State_CancelWindow_Move);
		const TArray<FBFTestMontageWindow>* Guard = Windows.Find(BFGameplayTags::State_CancelWindow_Guard);
		if (TestTrue(FString::Printf(TEXT("%s has one move and one guard window"), MontageName), Move && Guard && Move->Num() == 1 && Guard->Num() == 1))
		{
			TestEqual(FString::Printf(TEXT("%s: the guard window opens with the move window"), MontageName), (*Guard)[0].Start, (*Move)[0].Start, WindowTolerance);
			TestEqual(FString::Printf(TEXT("%s: the guard window ends with the move window"), MontageName), (*Guard)[0].End, (*Move)[0].End, WindowTolerance);
		}
	}

	const UClass* RegenClass = LoadClass<UGameplayEffect>(nullptr, RegenPath);
	const UClass* GuardRegenClass = LoadClass<UGameplayEffect>(nullptr, GuardRegenPath);
	if (TestNotNull(TEXT("GE_Player_StaminaRegen loads"), RegenClass) && TestNotNull(TEXT("GE_Player_StaminaRegenGuard loads"), GuardRegenClass))
	{
		const UGameplayEffect* Regen = GetDefault<UGameplayEffect>(RegenClass);
		const UGameplayEffect* GuardRegen = GetDefault<UGameplayEffect>(GuardRegenClass);
		float RegenTick = 0.f;
		float GuardRegenTick = 0.f;
		if (Regen->Modifiers.Num() == 1 && GuardRegen->Modifiers.Num() == 1)
		{
			Regen->Modifiers[0].ModifierMagnitude.GetStaticMagnitudeIfPossible(1.f, RegenTick);
			GuardRegen->Modifiers[0].ModifierMagnitude.GetStaticMagnitudeIfPossible(1.f, GuardRegenTick);
		}
		TestEqual(TEXT("The guard regen is half the regen"), GuardRegenTick, RegenTick * GuardRegenScale, 0.0001f);
		TestEqual(TEXT("The guard regen ticks like the regen"), GuardRegen->Period.GetValue(), Regen->Period.GetValue(), 0.0001f);
		TestTrue(TEXT("Lowering the guard does not restart the regen period"), Regen->PeriodicInhibitionPolicy == EGameplayEffectPeriodInhibitionRemovedPolicy::NeverReset);
		bool bHasRegen = false;
		bool bHasGuardRegen = false;
		for (const TSubclassOf<UGameplayEffect>& Effect : PlayerDefaults->StartupEffects)
		{
			bHasRegen |= Effect.Get() == RegenClass;
			bHasGuardRegen |= Effect.Get() == GuardRegenClass;
		}
		TestTrue(TEXT("The player starts with both regen effects"), bHasRegen && bHasGuardRegen);
	}
	return true;
}

bool FBFGuardHoldTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.RaiseGuardAndWait(*this))
	{
		return false;
	}
	Fixture.AdvanceFor(0.5);
	TestTrue(TEXT("The guard stays up while the button is held"), Fixture.Has(BFGameplayTags::State_Guard));
	TestTrue(TEXT("The guard ability is active"), Fixture.IsActive(GuardClassName));
	Fixture.LowerGuard();
	Fixture.Tick();
	TestFalse(TEXT("Releasing the button lowers the guard"), Fixture.Has(BFGameplayTags::State_Guard));
	TestFalse(TEXT("The guard ability ended"), Fixture.IsActive(GuardClassName));

	TestTrue(TEXT("The guard raises again"), Fixture.RaiseGuardAndWait(*this));
	Fixture.ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Dodge_Sprint);
	Fixture.Tick();
	TestFalse(TEXT("A sprint does not start during the guard"), Fixture.Has(BFGameplayTags::State_Sprint));
	TestTrue(TEXT("The guard stays up"), Fixture.Has(BFGameplayTags::State_Guard));
	Fixture.ASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Dodge_Sprint);
	return true;
}

bool FBFGuardBlockedByActionsTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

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
	Fixture.RaiseGuard();
	Fixture.Tick();
	TestFalse(TEXT("A guard does not start during an attack before the guard window"), Fixture.Has(BFGameplayTags::State_Guard));
	Fixture.LowerGuard();

	while (!Fixture.Has(BFGameplayTags::State_CancelWindow_Guard) && Fixture.Has(BFGameplayTags::State_Attack) && Fixture.Now() < 3.0)
	{
		Fixture.Tick();
	}
	TestTrue(TEXT("The attack opens the guard window"), Fixture.Has(BFGameplayTags::State_CancelWindow_Guard));
	Fixture.RaiseGuard();
	Fixture.Tick();
	TestTrue(TEXT("A guard starts in the guard window"), Fixture.Has(BFGameplayTags::State_Guard));
	TestFalse(TEXT("The guard ends the attack"), Fixture.Has(BFGameplayTags::State_Attack));

	Fixture.Press(BFGameplayTags::InputTag_Attack_Light);
	Fixture.Tick();
	TestTrue(TEXT("An attack starts from the guard"), Fixture.Has(BFGameplayTags::State_Attack));
	TestFalse(TEXT("The attack ends the guard"), Fixture.Has(BFGameplayTags::State_Guard));
	Fixture.LowerGuard();

	Fixture.AdvanceFor(2.0);
	if (!TestTrue(TEXT("The guard raises again after the attack"), Fixture.RaiseGuardAndWait(*this)))
	{
		return false;
	}
	Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	Fixture.Tick();
	TestTrue(TEXT("A Dodge Roll starts from the guard"), Fixture.Has(BFGameplayTags::State_Dodge));
	TestFalse(TEXT("The Dodge Roll ends the guard"), Fixture.Has(BFGameplayTags::State_Guard));
	Fixture.LowerGuard();
	Fixture.RaiseGuard();
	Fixture.Tick();
	TestFalse(TEXT("A guard does not start during the Dodge Roll before the guard window"), Fixture.Has(BFGameplayTags::State_Guard));
	Fixture.LowerGuard();

	Fixture.AdvanceFor(2.0);
	Fixture.ASC->AddLooseGameplayTag(BFGameplayTags::State_HitReact);
	Fixture.RaiseGuard();
	Fixture.Tick();
	TestFalse(TEXT("A guard does not start during a hit reaction"), Fixture.Has(BFGameplayTags::State_Guard));
	Fixture.LowerGuard();
	Fixture.ASC->RemoveLooseGameplayTag(BFGameplayTags::State_HitReact);
	return true;
}

bool FBFGuardFrontHitTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.RaiseGuardAndWait(*this))
	{
		return false;
	}
	const float HPBefore = Fixture.HP();
	const float StaminaBefore = Fixture.Stamina();
	Fixture.HitInFrame(FromFront);
	TestTrue(TEXT("The hit was blocked"), Fixture.Attacker->WasLastHitGuarded());
	TestEqual(TEXT("HP drops by the shield-reduced damage"), HPBefore - Fixture.HP(), Fixture.GuardedDamage(), 0.01f);
	TestTrue(TEXT("The shield reduces the damage"), Fixture.GuardedDamage() < Fixture.UnguardedDamage() * 0.25f);
	TestEqual(TEXT("Stamina drops by the guard cost"), StaminaBefore - Fixture.Stamina(), GuardCost, 0.01f);
	TestTrue(TEXT("The guard hit plays"), Fixture.Has(BFGameplayTags::State_GuardHit));
	TestFalse(TEXT("No hit reaction"), Fixture.Has(BFGameplayTags::State_HitReact));
	TestTrue(TEXT("The guard stays up"), Fixture.Has(BFGameplayTags::State_Guard));
	const UAnimMontage* Montage = Fixture.ActiveMontage();
	TestTrue(TEXT("The small guard hit montage plays"), Montage && Montage->GetName() == TEXT("AM_Player_GuardHit_Small"));
	TestTrue(TEXT("The guard hit holds the regen"), Fixture.Has(BFGameplayTags::State_StaminaRegenDelay));

	const float StaminaDuringHit = Fixture.Stamina();
	Fixture.AdvanceFor(0.5);
	TestEqual(TEXT("No regen during the guard hit"), Fixture.Stamina(), StaminaDuringHit, 0.01f);
	Fixture.AdvanceFor(1.0);
	TestFalse(TEXT("The guard hit ends"), Fixture.Has(BFGameplayTags::State_GuardHit));
	TestTrue(TEXT("The guard is still up after the guard hit"), Fixture.Has(BFGameplayTags::State_Guard));

	const float HPBeforeSide = Fixture.HP();
	Fixture.HitInFrame(FromRight);
	TestTrue(TEXT("A hit from the side edge (90) is blocked"), Fixture.Attacker->WasLastHitGuarded());
	TestEqual(TEXT("The side hit is reduced too"), HPBeforeSide - Fixture.HP(), Fixture.GuardedDamage(), 0.01f);
	Fixture.LowerGuard();
	return true;
}

bool FBFGuardBackHitTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.RaiseGuardAndWait(*this))
	{
		return false;
	}
	const float HPBefore = Fixture.HP();
	const float StaminaBefore = Fixture.Stamina();
	Fixture.HitInFrame(FromBack);
	TestFalse(TEXT("A hit from behind is not blocked"), Fixture.Attacker->WasLastHitGuarded());
	TestEqual(TEXT("HP drops by the full damage"), HPBefore - Fixture.HP(), Fixture.UnguardedDamage(), 0.01f);
	TestEqual(TEXT("Stamina does not pay a guard cost"), Fixture.Stamina(), StaminaBefore, 0.01f);
	TestTrue(TEXT("The hit reaction plays"), Fixture.Has(BFGameplayTags::State_HitReact));
	TestFalse(TEXT("The hit reaction ends the guard"), Fixture.Has(BFGameplayTags::State_Guard));
	TestFalse(TEXT("No guard hit"), Fixture.Has(BFGameplayTags::State_GuardHit));
	Fixture.LowerGuard();
	return true;
}

bool FBFGuardIFramesTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.RaiseGuardAndWait(*this))
	{
		return false;
	}
	Fixture.ASC->AddLooseGameplayTag(BFGameplayTags::State_IFrames);
	const float HPBefore = Fixture.HP();
	const float StaminaBefore = Fixture.Stamina();
	Fixture.HitInFrame(FromFront);
	TestTrue(TEXT("I-Frames negate the hit"), Fixture.Attacker->WasLastHitNegated());
	TestFalse(TEXT("The negated hit is not a guarded hit"), Fixture.Attacker->WasLastHitGuarded());
	TestEqual(TEXT("No HP loss"), Fixture.HP(), HPBefore, 0.01f);
	TestEqual(TEXT("No Stamina loss"), Fixture.Stamina(), StaminaBefore, 0.01f);
	TestFalse(TEXT("No guard hit"), Fixture.Has(BFGameplayTags::State_GuardHit));
	Fixture.ASC->RemoveLooseGameplayTag(BFGameplayTags::State_IFrames);
	Fixture.LowerGuard();
	return true;
}

bool FBFGuardWaivedTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	FBFScopedStaminaCostWaive CheatOn(1);
	if (!TestTrue(TEXT("The cheat is on"), Fixture.ASC->IsStaminaCostWaived()) || !Fixture.RaiseGuardAndWait(*this))
	{
		return false;
	}
	Fixture.SetStamina(10.f);
	Fixture.HitInFrame(FromFront);
	TestTrue(TEXT("The hit is blocked"), Fixture.Attacker->WasLastHitGuarded());
	TestEqual(TEXT("The cheat waives the guard cost"), Fixture.Stamina(), 10.f, 0.01f);
	TestTrue(TEXT("A waived cost is a guard hit, not a Guard Break"), Fixture.Has(BFGameplayTags::State_GuardHit) && !Fixture.Has(BFGameplayTags::State_GuardBreak));
	Fixture.LowerGuard();
	return true;
}

bool FBFGuardLargeHitTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	Fixture.Attack->GuardHitSize = EBFGuardHitSize::Large;
	if (!Fixture.RaiseGuardAndWait(*this))
	{
		return false;
	}
	const FVector Start = Fixture.Player->GetActorLocation();
	Fixture.HitInFrame(FromFront);
	const UAnimMontage* Montage = Fixture.ActiveMontage();
	TestTrue(TEXT("The large guard hit montage plays"), Montage && Montage->GetName() == TEXT("AM_Player_GuardHit_Large"));
	Fixture.AdvanceFor(1.4);
	// The test world has no floor, so root motion does not move the capsule here; PIE measures the 181 cm push.
	AddInfo(FString::Printf(TEXT("Large guard hit moved %.1f cm"), FVector::Dist2D(Start, Fixture.Player->GetActorLocation())));
	TestTrue(TEXT("The large guard hit plays a root motion montage"), Montage && Montage->HasRootMotion());
	Fixture.LowerGuard();
	return true;
}

bool FBFGuardGradeHitTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	struct FCase
	{
		EBFHitGrade Grade;
		EBFGuardHitSize AttackSize;
		const TCHAR* Montage;
	};
	for (const FCase& Case : { FCase{ EBFHitGrade::Stagger, EBFGuardHitSize::Small, TEXT("AM_Player_GuardHit_Small") },
		FCase{ EBFHitGrade::Stagger, EBFGuardHitSize::Large, TEXT("AM_Player_GuardHit_Large") },
		FCase{ EBFHitGrade::SmallBlow, EBFGuardHitSize::Small, TEXT("AM_Player_GuardHit_Large") },
		FCase{ EBFHitGrade::LargeBlow, EBFGuardHitSize::Small, TEXT("AM_Player_GuardHit_Large") },
		FCase{ EBFHitGrade::Faceplant, EBFGuardHitSize::Small, TEXT("AM_Player_GuardHit_Large") } })
	{
		const FString Name = FString::Printf(TEXT("%s with %s"), *UEnum::GetValueAsString(Case.Grade), *UEnum::GetValueAsString(Case.AttackSize));
		FFixture Fixture;
		if (!Fixture.Spawn(*this) || !Fixture.RaiseGuardAndWait(*this))
		{
			return false;
		}
		Fixture.Attack->HitGrade = Case.Grade;
		Fixture.Attack->GuardHitSize = Case.AttackSize;
		Fixture.HitInFrame(FromFront);
		const UAnimMontage* Montage = Fixture.ActiveMontage();
		TestTrue(*FString::Printf(TEXT("%s: the hit is blocked"), *Name), Fixture.Attacker->WasLastHitGuarded());
		TestTrue(*FString::Printf(TEXT("%s: %s plays"), *Name, Case.Montage), Montage && Montage->GetName() == Case.Montage);
		TestTrue(*FString::Printf(TEXT("%s: a guard hit, not a hit reaction"), *Name), Fixture.Has(BFGameplayTags::State_GuardHit) && !Fixture.Has(BFGameplayTags::State_HitReact));
		TestFalse(*FString::Printf(TEXT("%s: no State.IFrames from a small blow montage"), *Name), Fixture.Has(BFGameplayTags::State_IFrames));
		Fixture.LowerGuard();
	}

	for (const EBFHitGrade Grade : { EBFHitGrade::SmallBlow, EBFHitGrade::LargeBlow, EBFHitGrade::Faceplant })
	{
		const FString Name = UEnum::GetValueAsString(Grade);
		FFixture Fixture;
		if (!Fixture.Spawn(*this) || !Fixture.RaiseGuardAndWait(*this))
		{
			return false;
		}
		Fixture.Attack->HitGrade = Grade;
		Fixture.SetStamina(GuardCost * 0.5f);
		Fixture.HitInFrame(FromFront);
		const UAnimMontage* Montage = Fixture.ActiveMontage();
		TestTrue(*FString::Printf(TEXT("%s without enough Stamina: Guard Break starts"), *Name), Fixture.Has(BFGameplayTags::State_GuardBreak) && !Fixture.Has(BFGameplayTags::State_GuardHit));
		TestTrue(*FString::Printf(TEXT("%s without enough Stamina: the Guard Break montage plays"), *Name), Montage && Montage->GetName() == TEXT("AM_Player_GuardBreak"));
		TestFalse(*FString::Printf(TEXT("%s without enough Stamina: no hit reaction"), *Name), Fixture.Has(BFGameplayTags::State_HitReact));
		Fixture.LowerGuard();
	}
	return true;
}

bool FBFGuardBreakTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.RaiseGuardAndWait(*this))
	{
		return false;
	}
	Fixture.SetStamina(GuardCost);
	const float HPBefore = Fixture.HP();
	Fixture.HitInFrame(FromFront);
	// Guard Break runs on the player's own clock: the hit stop slows it for its first frames, so its length is summed from
	// the player's time dilation (montage time), not from world time.
	double BreakSeconds = 0.0;
	TestTrue(TEXT("The hit is blocked"), Fixture.Attacker->WasLastHitGuarded());
	TestEqual(TEXT("An exact cost leaves Stamina at 0"), Fixture.Stamina(), 0.f, 0.01f);
	TestEqual(TEXT("The Guard Break hit still takes the shield-reduced damage"), HPBefore - Fixture.HP(), Fixture.GuardedDamage(), 0.01f);
	TestTrue(TEXT("Guard Break starts"), Fixture.Has(BFGameplayTags::State_GuardBreak));
	TestFalse(TEXT("The guard is down"), Fixture.Has(BFGameplayTags::State_Guard));
	TestFalse(TEXT("No guard hit"), Fixture.Has(BFGameplayTags::State_GuardHit));
	TestFalse(TEXT("No hit reaction"), Fixture.Has(BFGameplayTags::State_HitReact));
	UAnimMontage* Montage = Fixture.ActiveMontage();
	if (!TestTrue(TEXT("The Guard Break montage plays"), Montage && Montage->GetName() == TEXT("AM_Player_GuardBreak")))
	{
		return false;
	}

	Fixture.RaiseGuard();
	Fixture.Tick();
	TestFalse(TEXT("The guard does not raise during Guard Break"), Fixture.Has(BFGameplayTags::State_Guard));
	Fixture.LowerGuard();
	Fixture.Press(BFGameplayTags::InputTag_Attack_Light);
	Fixture.Tick();
	TestFalse(TEXT("An attack does not start during Guard Break"), Fixture.Has(BFGameplayTags::State_Attack));
	Fixture.ASC->ClearInputBuffer();

	while (!Fixture.Has(BFGameplayTags::State_CancelWindow_Dodge) && Fixture.Has(BFGameplayTags::State_GuardBreak) && Fixture.Now() < 4.0)
	{
		Fixture.Tick();
		BreakSeconds += TickSeconds * Fixture.Player->GetActorTimeDilation();
	}
	const float DodgeOpen = Fixture.MontagePosition(Montage);
	TestEqual(TEXT("The dodge window opens at 1.5 s of Guard Break"), DodgeOpen, GuardBreakDodgeSeconds, FrameTolerance);
	TestTrue(TEXT("Guard Break is still on when the dodge opens"), Fixture.Has(BFGameplayTags::State_GuardBreak));
	TestFalse(TEXT("The regen delay counted from the Guard Break hit is over"), Fixture.Has(BFGameplayTags::State_StaminaRegenDelay));
	TestTrue(TEXT("Stamina regenerates during Guard Break"), Fixture.Stamina() > 0.f);
	AddInfo(FString::Printf(TEXT("Stamina when the dodge opens %.2f"), Fixture.Stamina()));

	Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	Fixture.Tick();
	TestTrue(TEXT("A Dodge Roll starts in the Guard Break dodge window without refilled Stamina"), Fixture.Has(BFGameplayTags::State_Dodge));
	TestFalse(TEXT("The Dodge Roll ends Guard Break"), Fixture.Has(BFGameplayTags::State_GuardBreak));

	FFixture Rest;
	if (!Rest.Spawn(*this) || !Rest.RaiseGuardAndWait(*this))
	{
		return false;
	}
	Rest.SetStamina(GuardCost);
	Rest.HitInFrame(FromFront);
	if (!TestTrue(TEXT("The second Guard Break starts"), Rest.Has(BFGameplayTags::State_GuardBreak)))
	{
		return false;
	}
	double LastInBreakSeconds = 0.0;
	double EndedSeconds = 0.0;
	while (Rest.Has(BFGameplayTags::State_GuardBreak) && Rest.Now() < 8.0)
	{
		LastInBreakSeconds = EndedSeconds;
		Rest.Tick();
		EndedSeconds += TickSeconds * Rest.Player->GetActorTimeDilation();
	}
	AddInfo(FString::Printf(TEXT("Guard Break ended between %.4f s and %.4f s"), LastInBreakSeconds, EndedSeconds));
	TestFalse(TEXT("Guard Break ends"), Rest.Has(BFGameplayTags::State_GuardBreak));
	TestTrue(TEXT("Guard Break ends at 2.0 s"), LastInBreakSeconds <= GuardBreakSeconds + FrameTolerance && EndedSeconds >= GuardBreakSeconds - FrameTolerance);
	TestTrue(TEXT("Stamina has regenerated by the end of Guard Break"), Rest.Stamina() > 0.f);
	Rest.Press(BFGameplayTags::InputTag_Attack_Light);
	Rest.Tick();
	TestTrue(TEXT("An attack starts after Guard Break without refilled Stamina"), Rest.Has(BFGameplayTags::State_Attack));
	return true;
}

bool FBFGuardBreakOverflowTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.RaiseGuardAndWait(*this))
	{
		return false;
	}
	constexpr float Overflow = 30.f;
	Fixture.SetStamina(GuardCost);
	Fixture.Attack->GuardStaminaCost = GuardCost + Overflow;
	Fixture.HitInFrame(FromFront);
	TestEqual(TEXT("The cost past the Stamina left takes Stamina below 0"), Fixture.Stamina(), -Overflow, 0.01f);
	if (!TestTrue(TEXT("Guard Break starts"), Fixture.Has(BFGameplayTags::State_GuardBreak)))
	{
		return false;
	}
	UAnimMontage* Montage = Fixture.ActiveMontage();

	double BreakSeconds = 0.0;
	while (!Fixture.Has(BFGameplayTags::State_CancelWindow_Dodge) && Fixture.Has(BFGameplayTags::State_GuardBreak) && Fixture.Now() < 4.0)
	{
		Fixture.Tick();
		BreakSeconds += TickSeconds * Fixture.Player->GetActorTimeDilation();
	}
	TestTrue(TEXT("The dodge window opens"), Fixture.Has(BFGameplayTags::State_CancelWindow_Dodge));
	TestTrue(TEXT("Stamina is still below 0 when the dodge window opens"), Fixture.Stamina() <= 0.f);
	Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	Fixture.Tick();
	BreakSeconds += TickSeconds * Fixture.Player->GetActorTimeDilation();
	TestFalse(TEXT("A Dodge Roll does not start while Stamina is below 0"), Fixture.Has(BFGameplayTags::State_Dodge));
	Fixture.ASC->ClearInputBuffer();

	while (Fixture.Stamina() <= 0.f && Fixture.Has(BFGameplayTags::State_GuardBreak) && Fixture.Now() < 5.0)
	{
		Fixture.Tick();
		BreakSeconds += TickSeconds * Fixture.Player->GetActorTimeDilation();
	}
	AddInfo(FString::Printf(TEXT("Stamina rose above 0 at %.4f s of Guard Break (montage %.4f), Stamina %.2f"), BreakSeconds,
		Fixture.MontagePosition(Montage), Fixture.Stamina()));
	const double Expected = RegenDelaySeconds + Overflow / RegenPerSecond;
	TestTrue(TEXT("Stamina rises above 0 after the regen delay plus the overflow over the regen rate"), FMath::Abs(BreakSeconds - Expected) <= 0.1 + FrameTolerance);
	TestTrue(TEXT("Guard Break is still on"), Fixture.Has(BFGameplayTags::State_GuardBreak));
	Fixture.Press(BFGameplayTags::InputTag_Dodge_DodgeRoll);
	Fixture.Tick();
	TestTrue(TEXT("A Dodge Roll starts once Stamina is above 0"), Fixture.Has(BFGameplayTags::State_Dodge));
	return true;
}

bool FBFGuardStaminaFloorTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.RaiseGuardAndWait(*this))
	{
		return false;
	}
	const float MaxStamina = Fixture.ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetMaxStaminaAttribute());
	Fixture.Attack->GuardStaminaCost = MaxStamina * 10.f;
	Fixture.HitInFrame(FromFront);
	TestEqual(TEXT("Stamina stops at -MaxStamina"), Fixture.Stamina(), -MaxStamina * GuardStaminaFloorScale, 0.01f);
	TestTrue(TEXT("Guard Break starts"), Fixture.Has(BFGameplayTags::State_GuardBreak));
	return true;
}

bool FBFGuardBlockAtZeroTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	Fixture.SetStamina(0.f);
	if (!TestTrue(TEXT("The guard raises at 0 Stamina"), Fixture.RaiseGuardAndWait(*this)))
	{
		return false;
	}
	const float HPBefore = Fixture.HP();
	Fixture.HitInFrame(FromFront);
	TestTrue(TEXT("The hit is blocked"), Fixture.Attacker->WasLastHitGuarded());
	TestTrue(TEXT("Blocking at 0 Stamina breaks the guard at once"), Fixture.Has(BFGameplayTags::State_GuardBreak));
	TestFalse(TEXT("No guard hit"), Fixture.Has(BFGameplayTags::State_GuardHit));
	TestEqual(TEXT("The cost takes Stamina below 0"), Fixture.Stamina(), -GuardCost, 0.01f);
	TestEqual(TEXT("The hit takes the shield-reduced damage"), HPBefore - Fixture.HP(), Fixture.GuardedDamage(), 0.01f);
	return true;
}

bool FBFGuardBreakHitTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this) || !Fixture.RaiseGuardAndWait(*this))
	{
		return false;
	}
	Fixture.SetStamina(5.f);
	Fixture.HitInFrame(FromFront);
	if (!TestTrue(TEXT("Guard Break starts"), Fixture.Has(BFGameplayTags::State_GuardBreak)))
	{
		return false;
	}
	Fixture.AdvanceFor(0.5);
	const float HPBefore = Fixture.HP();
	Fixture.HitInFrame(FromFront);
	TestFalse(TEXT("A hit during Guard Break is not blocked"), Fixture.Attacker->WasLastHitGuarded());
	TestEqual(TEXT("It takes the full damage"), HPBefore - Fixture.HP(), Fixture.UnguardedDamage(), 0.01f);
	TestTrue(TEXT("The hit reaction plays"), Fixture.Has(BFGameplayTags::State_HitReact));
	TestFalse(TEXT("The hit reaction cuts Guard Break"), Fixture.Has(BFGameplayTags::State_GuardBreak));
	Fixture.LowerGuard();
	return true;
}

bool FBFGuardRegenTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	// Lowering Stamina restarts the 1.0 s regen delay, so each rate is read after it.
	Fixture.SetStamina(10.f);
	Fixture.AdvanceFor(1.2);
	const float FreeStart = Fixture.Stamina();
	Fixture.AdvanceFor(1.0);
	const float FreeRate = Fixture.Stamina() - FreeStart;

	if (!Fixture.RaiseGuardAndWait(*this))
	{
		return false;
	}
	Fixture.SetStamina(10.f);
	Fixture.AdvanceFor(1.2);
	const float GuardStart = Fixture.Stamina();
	Fixture.AdvanceFor(1.0);
	const float GuardRate = Fixture.Stamina() - GuardStart;
	AddInfo(FString::Printf(TEXT("Regen per second: free %.2f, guarding %.2f"), FreeRate, GuardRate));
	TestEqual(TEXT("Free regen runs at the regen rate"), FreeRate, RegenPerSecond, RegenPerSecond * 0.1f);
	TestEqual(TEXT("Guard regen runs at half the rate"), GuardRate, RegenPerSecond * GuardRegenScale, RegenPerSecond * 0.1f);
	Fixture.LowerGuard();
	return true;
}

bool FBFGuardMashRegenTest::RunTest(const FString& Parameters)
{
	using namespace BFGuardTestData;

	constexpr double WindowSeconds = 1.0;
	constexpr float StartStamina = 10.f;
	const double MashPeriods[] = { 0.0333, 0.07, 0.1, 0.2 };

	float IdleGain = 0.f;
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.SetStamina(StartStamina);
		Fixture.AdvanceFor(RegenDelaySeconds + 0.05);
		const float Start = Fixture.Stamina();
		Fixture.AdvanceFor(WindowSeconds);
		IdleGain = Fixture.Stamina() - Start;
		const float MaxStamina = Fixture.ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetMaxStaminaAttribute());
		TestTrue(TEXT("Standing still does not reach MaxStamina inside the window"), Fixture.Stamina() < MaxStamina);
		TestTrue(TEXT("Standing still regens"), IdleGain > 0.f);
	}
	for (const double Period : MashPeriods)
	{
		FFixture Fixture;
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.SetStamina(StartStamina);
		Fixture.AdvanceFor(RegenDelaySeconds + 0.05);
		const float Start = Fixture.Stamina();
		const double End = Fixture.Now() + WindowSeconds;
		int32 Raises = 0;
		while (Fixture.Now() + TickSeconds * 0.5 < End)
		{
			Fixture.RaiseGuard();
			Fixture.AdvanceFor(FMath::Min(Period * 0.5, End - Fixture.Now()));
			Raises += Fixture.Has(BFGameplayTags::State_Guard) ? 1 : 0;
			Fixture.LowerGuard();
			Fixture.AdvanceFor(FMath::Max(0.0, FMath::Min(Period * 0.5, End - Fixture.Now())));
		}
		const float Gain = Fixture.Stamina() - Start;
		AddInfo(FString::Printf(TEXT("Mash period %.4f s: %d guards, gain %.2f, idle gain %.2f"), Period, Raises, Gain, IdleGain));
		TestTrue(FString::Printf(TEXT("Mashing with a %.4f s period raises the guard"), Period), Raises > 0);
		TestTrue(FString::Printf(TEXT("Mashing with a %.4f s period regens no more than standing still"), Period), Gain <= IdleGain + 0.01f);
	}
	return true;
}

#endif
