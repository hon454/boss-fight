#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossBodyPushOutComponent.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossIntroSettings.h"
#include "Camera/BFIntroCameraPlayer.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Components/StateTreeAIComponent.h"
#include "GameplayEffect.h"
#include "LevelSequence.h"
#include "MovieScene.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Player/BFIntroSubsystem.h"
#include "Player/BFPlayerController.h"
#include "Sections/MovieSceneCameraCutSection.h"
#include "Tests/BFTestWorld.h"
#include "Tracks/MovieSceneCameraCutTrack.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroByDistanceTest, "BossFight.Intro.Flow.ComingNear",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroByDamageTest, "BossFight.Intro.Flow.HittingFirst",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroRunningAttackTest, "BossFight.Intro.Flow.RunningAttackGoesOn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroDeathTest, "BossFight.Intro.Flow.DeathsStartNoIntro",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroSkipTest, "BossFight.Intro.Flow.SkipReachesTheSameEnd",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroRetryBeforeTest, "BossFight.Intro.Flow.RetryBeforeTheIntro",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroRetryDuringTest, "BossFight.Intro.Flow.RetryGivesEverythingBack",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroWorldEndTest, "BossFight.Intro.Flow.WorldEndsDuringTheIntro",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroBodyTest, "BossFight.Intro.Flow.PlayerIsOutOfTheBody",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroTakesTest, "BossFight.Intro.Takes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFIntroFlowTestData
{
	const TCHAR* const PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const CombatSettingsPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Combat.DA_Dragon_Combat");
	const TCHAR* const AwakenMontageName = TEXT("AM_Dragon_Equip");
	const FName Dormant(TEXT("Dormant"));
	const FName Awaken(TEXT("Awaken"));
	const FName Phase1(TEXT("Phase1"));
	const FString PlayerHasEverything(TEXT("input=1 hidden=0 camera=0 fade=0 darkness=0.00"));
	constexpr float TickSeconds = 1.f / 60.f;
	// Two frames.
	constexpr float TimeTolerance = 2.f * TickSeconds + 0.001f;
	// Longer than any intro.
	constexpr float MaxIntroSeconds = 20.f;
	// Out of reach of the intro (2500 cm), and in reach.
	constexpr float FarDistance = 4000.f;
	constexpr float NearDistance = 2300.f;

	struct FIntroScene
	{
		FBFTestWorld World;
		ABFPlayerCharacter* Player = nullptr;
		ABFPlayerController* Controller = nullptr;
		ABFBossCharacter* Dragon = nullptr;
		UStateTreeAIComponent* Tree = nullptr;
		UAbilitySystemComponent* DragonASC = nullptr;
		UBFIntroSubsystem* Intro = nullptr;

		bool IsIn(FName State) const { return Tree->GetActiveStateNames().Contains(State); }
		FString States() const { return FString::JoinBy(Tree->GetActiveStateNames(), TEXT("/"), [](FName Name) { return Name.ToString(); }); }
		UBFAbilitySystemComponent& PlayerASC() const { return *Player->GetBFAbilitySystemComponent(); }
		bool DragonHas(const FGameplayTag& Tag) const { return DragonASC->HasMatchingGameplayTag(Tag); }

		void Tick()
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
		}

		float TickWhile(TFunctionRef<bool()> Goes, float MaxSeconds = MaxIntroSeconds)
		{
			float Seconds = 0.f;
			while (Seconds < MaxSeconds && Goes())
			{
				Tick();
				Seconds += TickSeconds;
			}
			return Seconds;
		}

		void TickFor(float Seconds)
		{
			TickWhile([]() { return true; }, Seconds);
		}

		// Ticks until the phase begins. The seconds it took, or the limit when it does not begin.
		float TickTo(EBFIntroPhase Phase)
		{
			return TickWhile([this, Phase]() { return Intro->GetPhase() != Phase; });
		}

		void MovePlayer(float Distance) const
		{
			Player->SetActorLocation(FVector(Distance, 0.f, Player->GetActorLocation().Z));
		}

		// The time of the awakening's montage, or -1 when it does not play.
		float AwakenSeconds() const
		{
			const UAnimInstance* AnimInstance = Dragon->GetMesh()->GetAnimInstance();
			const UAnimMontage* Montage = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
			return Montage && Montage->GetName() == AwakenMontageName ? AnimInstance->Montage_GetPosition(Montage) : -1.f;
		}

		// What the player has: the control, the body and the view. A sequence sets the view target only for a game with a local player, so
		// the smoke test looks at that.
		FString DescribePlayer() const
		{
			return FString::Printf(TEXT("input=%d hidden=%d camera=%d fade=%d darkness=%.2f"), Player->InputEnabled() ? 1 : 0, Player->IsHidden() ? 1 : 0,
				Intro->GetCamera() && Intro->GetCamera()->IsActive() ? 1 : 0,
				Controller->PlayerCameraManager && Controller->PlayerCameraManager->bEnableFading ? 1 : 0, Intro->GetDarkness());
		}

		FString DescribeDragon() const
		{
			FGameplayTagContainer Tags;
			DragonASC->GetOwnedGameplayTags(Tags);
			TArray<FString> Names;
			for (const FGameplayTag& Tag : Tags)
			{
				Names.Add(Tag.ToString());
			}
			Names.Sort();
			return FString::Printf(TEXT("states=%s at=%s yaw=%.0f montage=%s tags=[%s]"), *States(), *Dragon->GetActorLocation().ToCompactString(), Dragon->GetActorRotation().Yaw,
				*GetNameSafe(Dragon->GetMesh()->GetAnimInstance()->GetCurrentActiveMontage()), *FString::Join(Names, TEXT(" ")));
		}
	};

	void SetHP(UAbilitySystemComponent& ASC, float HP)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>();
		Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
		FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = UBFCombatAttributeSet::GetHPAttribute();
		Modifier.ModifierOp = EGameplayModOp::Override;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(HP));
		ASC.ApplyGameplayEffectToSelf(Effect, 1.f, ASC.MakeEffectContext());
	}

	void DamageDragon(const FIntroScene& Scene)
	{
		SetHP(*Scene.DragonASC, Scene.DragonASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()) * 0.9f);
	}

	// The dragon looks along +X at the origin and waits for its intro, asleep. The player stands far in front of it and faces it.
	bool SetUp(FAutomationTestBase& Test, FIntroScene& Scene)
	{
		// Without a local player the controller has no held keys to look at, and says so.
		Test.AddExpectedMessagePlain(TEXT("cannot keep the held buttons inert"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, -1);
		UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerClassPath);
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		if (!Test.TestNotNull(TEXT("Player blueprint loads"), PlayerClass) || !Test.TestNotNull(TEXT("Dragon blueprint loads"), DragonClass))
		{
			return false;
		}
		UWorld* World = Scene.World.Get();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Scene.Player = World->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform(FRotator(0.f, 180.f, 0.f), FVector(FarDistance, 0.f, 0.f)), Params);
		Scene.Controller = Scene.World.Spawn<ABFPlayerController>();
		if (!Test.TestNotNull(TEXT("Player spawns"), Scene.Player) || !Test.TestNotNull(TEXT("Player controller spawns"), Scene.Controller))
		{
			return false;
		}
		Scene.Controller->SetAsLocalPlayerController();
		Scene.Controller->Possess(Scene.Player);
		Scene.Player->GetCharacterMovement()->GravityScale = 0.f;
		Scene.Player->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

		Params.CustomPreSpawnInitialization = [](AActor* Actor)
		{
			ABFBossCharacter* Boss = CastChecked<ABFBossCharacter>(Actor);
			Boss->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
			Boss->bStartAIOnBeginPlay = false;
		};
		Scene.Dragon = World->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
		Scene.Tree = Scene.Dragon ? Scene.Dragon->GetStateTreeAI() : nullptr;
		Scene.Intro = World->GetSubsystem<UBFIntroSubsystem>();
		if (!Test.TestNotNull(TEXT("Dragon spawns with a boss AI controller"), Scene.Tree) || !Test.TestNotNull(TEXT("The world has an intro"), Scene.Intro))
		{
			return false;
		}
		Scene.Dragon->GetCharacterMovement()->GravityScale = 0.f;
		Scene.DragonASC = Scene.Dragon->GetAbilitySystemComponent();
		if (!Test.TestTrue(TEXT("The dragon has an intro to wait for"), Scene.Intro->Arm(*Scene.Dragon)))
		{
			return false;
		}
		Scene.Tree->StartLogic();
		Scene.Tick();
		return Test.TestTrue(FString::Printf(TEXT("The dragon sleeps (in %s)"), *Scene.States()), Scene.IsIn(Dormant));
	}

	// Everything the player and the dragon have as the fight lights up. Read in the tick in which it does.
	void ExpectFightBegins(FAutomationTestBase& Test, const FIntroScene& Scene, const FString& Case)
	{
		Test.TestTrue(FString::Printf(TEXT("%s: the dragon is in Phase1 (in %s)"), *Case, *Scene.States()), Scene.IsIn(Phase1));
		Test.TestTrue(Case + TEXT(": the awakening is over"), Scene.AwakenSeconds() < 0.f);
		Test.TestTrue(Case + TEXT(": the roar is on cooldown"), Scene.DragonHas(BFGameplayTags::Cooldown_Dragon_Roar));
		Test.TestFalse(Case + TEXT(": the dragon does not attack yet"), Scene.DragonHas(BFGameplayTags::State_Attack));
		Test.TestFalse(Case + TEXT(": nothing holds the dragon any more"), Scene.DragonHas(BFGameplayTags::State_IntroPending) || Scene.DragonHas(BFGameplayTags::State_HoldAttack));
		Test.TestTrue(Case + TEXT(": the player hears input"), Scene.Player->InputEnabled());
		Test.TestFalse(Case + TEXT(": the player shows"), Scene.Player->IsHidden());
		Test.TestTrue(FString::Printf(TEXT("%s: the take's camera is gone (%s)"), *Case, *Scene.DescribePlayer()), !Scene.Intro->GetCamera()->IsActive());
	}

	// A time in the intro: a phase, and how long after its start.
	struct FMoment
	{
		const TCHAR* Name;
		EBFIntroPhase Phase;
		float Seconds;
	};

	// Brings the player near and ticks to the moment.
	bool RunTo(FAutomationTestBase& Test, FIntroScene& Scene, const FMoment& Moment)
	{
		Scene.MovePlayer(NearDistance);
		Scene.Tick();
		Scene.TickTo(Moment.Phase);
		Scene.TickFor(Moment.Seconds);
		return Test.TestTrue(FString::Printf(TEXT("%s: the intro is there"), Moment.Name), Scene.Intro->GetPhase() == Moment.Phase);
	}
}

bool FBFIntroByDistanceTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	FIntroScene Scene;
	if (!SetUp(*this, Scene))
	{
		return false;
	}
	const UBFBossIntroSettings& Settings = *Scene.Dragon->GetCombat()->GetSettings()->Intro;
	const ULevelSequence& Sequence = *Settings.GetActiveTake()->Sequence;
	const float Wake = UBFIntroCameraPlayer::FindMarkSeconds(Sequence, UBFIntroSubsystem::WakeMark).Get(0.f);
	Scene.TickFor(1.f);
	TestTrue(TEXT("Far away the intro waits"), Scene.Intro->GetPhase() == EBFIntroPhase::Waiting);
	TestFalse(TEXT("There is nothing to skip"), Scene.Intro->TrySkip());

	Scene.Player->ApplyMoveInput(FVector2D(0.f, 1.f));
	Scene.MovePlayer(NearDistance);
	Scene.Tick();
	TestTrue(TEXT("Near, the screen darkens"), Scene.Intro->GetPhase() == EBFIntroPhase::FadingOut);
	TestFalse(TEXT("The player hears no input from then on"), Scene.Player->InputEnabled());
	TestTrue(TEXT("The held stick is let go"), Scene.Player->GetMoveInput().IsZero());
	TestFalse(TEXT("The take waits for the black screen"), Scene.Intro->GetCamera()->IsActive());
	const float FadeOut = Scene.TickTo(EBFIntroPhase::Playing);
	TestEqual(TEXT("Seconds until the screen is black"), FadeOut, Settings.FadeSeconds, TimeTolerance);
	TestTrue(FString::Printf(TEXT("The dragon sleeps while the take begins (in %s)"), *Scene.States()), Scene.IsIn(Dormant));
	TestTrue(TEXT("The player is out of the take"), Scene.Player->IsHidden());
	TestTrue(TEXT("The take plays from its first cut"), Scene.Intro->GetCamera()->IsActive() && Scene.Intro->GetCamera()->GetSeconds() < TimeTolerance);

	const float Asleep = Scene.TickWhile([&Scene]() { return Scene.IsIn(Dormant); });
	TestEqual(TEXT("The dragon wakes at the take's mark"), Asleep, Wake, TimeTolerance);
	TestTrue(FString::Printf(TEXT("It wakes into Awaken (in %s)"), *Scene.States()), Scene.IsIn(Awaken));
	const FVector WakePlace = Scene.Dragon->GetActorLocation();
	const float Take = Asleep + Scene.TickTo(EBFIntroPhase::Ending);
	TestEqual(TEXT("The take darkens one fade before its end"), Take, UBFIntroCameraPlayer::GetLengthSeconds(Sequence) - Settings.FadeSeconds, TimeTolerance);
	TestTrue(FString::Printf(TEXT("The dragon still roars then (in %s, montage at %.2f s)"), *Scene.States(), Scene.AwakenSeconds()), Scene.IsIn(Awaken) && Scene.AwakenSeconds() > 0.f);
	TestFalse(TEXT("The end cannot be skipped"), Scene.Intro->TrySkip());

	const float Ending = Scene.TickTo(EBFIntroPhase::Black);
	TestEqual(TEXT("The screen is black"), Scene.Intro->GetDarkness(), 1.f);
	TestTrue(TEXT("In the first black frame the take's camera is gone"), !Scene.Intro->GetCamera()->IsActive());
	TestFalse(TEXT("In the first black frame the player shows again"), Scene.Player->IsHidden());
	TestFalse(TEXT("The black screen cannot be skipped"), Scene.Intro->TrySkip());
	int32 AttackFrames = 0;
	int32 InputFrames = 0;
	int32 LightFrames = 0;
	const float Black = Scene.TickWhile([&]()
	{
		const bool bGoes = Scene.Intro->GetPhase() == EBFIntroPhase::Black;
		AttackFrames += bGoes && Scene.DragonHas(BFGameplayTags::State_Attack) ? 1 : 0;
		InputFrames += bGoes && Scene.Player->InputEnabled() ? 1 : 0;
		LightFrames += bGoes && Scene.Intro->GetDarkness() < 1.f ? 1 : 0;
		return bGoes;
	});
	TestEqual(TEXT("The dragon attacks in no black frame"), AttackFrames, 0);
	TestEqual(TEXT("The player hears input in no black frame"), InputFrames, 0);
	TestEqual(TEXT("The screen lights up in no black frame"), LightFrames, 0);
	TestEqual(TEXT("Seconds of black"), Black, Settings.BlackSeconds, TimeTolerance);
	TestTrue(TEXT("The fight lights up next"), Scene.Intro->GetPhase() == EBFIntroPhase::FadingIn);
	ExpectFightBegins(*this, Scene, TEXT("The fight lights up"));
	TestTrue(FString::Printf(TEXT("The dragon stands where it slept (moved %s)"), *(Scene.Dragon->GetActorLocation() - WakePlace).ToCompactString()), Scene.Dragon->GetActorLocation().Equals(WakePlace, 1.f));
	const float Total = FadeOut + Take + Ending + Black;
	AddInfo(FString::Printf(TEXT("Seconds from the start until the player has the control: %.3f"), Total));
	TestTrue(FString::Printf(TEXT("The intro gives the control back within 12 s (%.3f s)"), Total), Total <= 12.f);
	TestFalse(TEXT("The last fade cannot be skipped"), Scene.Intro->TrySkip());

	Scene.TickTo(EBFIntroPhase::Done);
	TestEqual(TEXT("After the intro the player has everything"), Scene.DescribePlayer(), PlayerHasEverything);
	Scene.TickFor(1.f);
	TestTrue(TEXT("The intro is over for good"), Scene.Intro->GetPhase() == EBFIntroPhase::Done);
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFIntroByDamageTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	FIntroScene Scene;
	if (!SetUp(*this, Scene))
	{
		return false;
	}
	const UBFBossIntroSettings& Settings = *Scene.Dragon->GetCombat()->GetSettings()->Intro;
	const ULevelSequence& Sequence = *Settings.GetActiveTake()->Sequence;
	const float Wake = UBFIntroCameraPlayer::FindMarkSeconds(Sequence, UBFIntroSubsystem::WakeMark).Get(0.f);
	DamageDragon(Scene);
	Scene.Tick();
	TestTrue(TEXT("A hit starts the intro from any distance"), Scene.Intro->GetPhase() == EBFIntroPhase::FadingOut);
	int32 AwakeFrames = 0;
	const float FadeOut = Scene.TickWhile([&]()
	{
		const bool bGoes = Scene.Intro->GetPhase() == EBFIntroPhase::FadingOut;
		AwakeFrames += bGoes && !Scene.IsIn(Dormant) ? 1 : 0;
		return bGoes;
	});
	TestEqual(TEXT("The dragon is awake in no frame while the screen darkens"), AwakeFrames, 0);
	TestEqual(TEXT("The take begins at the cut where the dragon wakes"), Scene.Intro->GetCamera()->GetSeconds(), Wake, TimeTolerance);
	Scene.Tick();
	TestTrue(FString::Printf(TEXT("The dragon wakes as the take begins (in %s, montage at %.3f s)"), *Scene.States(), Scene.AwakenSeconds()),
		Scene.IsIn(Awaken) && Scene.AwakenSeconds() >= 0.f && Scene.AwakenSeconds() < TimeTolerance);
	const float Total = FadeOut + TickSeconds + Scene.TickTo(EBFIntroPhase::FadingIn);
	AddInfo(FString::Printf(TEXT("Seconds from the hit until the player has the control: %.3f"), Total));
	TestEqual(TEXT("The intro is shorter by the sleeping cuts"), Total,
		Settings.FadeSeconds + UBFIntroCameraPlayer::GetLengthSeconds(Sequence) - Wake + Settings.BlackSeconds, 2.f * TimeTolerance);
	ExpectFightBegins(*this, Scene, TEXT("After a hit"));
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFIntroRunningAttackTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	FIntroScene Scene;
	if (!SetUp(*this, Scene))
	{
		return false;
	}
	UBFAbilitySystemComponent& ASC = Scene.PlayerASC();
	for (int32 Press = 0; Press < 2; ++Press)
	{
		ASC.AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
		ASC.AbilityInputTagReleased(BFGameplayTags::InputTag_Attack_Light);
	}
	UAnimInstance* AnimInstance = Scene.Player->GetMesh()->GetAnimInstance();
	const UAnimMontage* Attack = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
	if (!TestTrue(TEXT("The player attacks, with the next attack buffered"), Attack && ASC.HasMatchingGameplayTag(BFGameplayTags::State_Attack) && ASC.GetBufferedInput().IsSet()))
	{
		return false;
	}
	Scene.MovePlayer(NearDistance);
	Scene.Tick();
	TestTrue(TEXT("The intro starts during the attack"), Scene.Intro->GetPhase() == EBFIntroPhase::FadingOut);
	TestTrue(TEXT("The attack goes on"), AnimInstance->Montage_IsPlaying(Attack));
	TestFalse(TEXT("The buffered attack is dropped"), ASC.GetBufferedInput().IsSet());
	float LastPosition = 0.f;
	const float AttackSeconds = Scene.TickWhile([&]()
	{
		const bool bPlays = AnimInstance->GetCurrentActiveMontage() == Attack;
		LastPosition = bPlays ? AnimInstance->Montage_GetPosition(Attack) : LastPosition;
		return bPlays;
	}, 5.f);
	// The montage blends out as it ends.
	TestTrue(FString::Printf(TEXT("The attack runs to its end (%.2f s of %.2f, blend out %.2f, over after %.2f s)"), LastPosition, Attack->GetPlayLength(),
		Attack->BlendOut.GetBlendTime(), AttackSeconds), LastPosition >= Attack->GetPlayLength() - Attack->BlendOut.GetBlendTime() - TimeTolerance);
	TestTrue(TEXT("The intro still runs then"), Scene.Intro->GetPhase() == EBFIntroPhase::Playing);
	Scene.TickFor(0.5f);
	TestTrue(TEXT("No other action follows"), AnimInstance->GetCurrentActiveMontage() == nullptr);
	TestTrue(FString::Printf(TEXT("The player stands still (%.1f cm/s)"), Scene.Player->GetVelocity().Size2D()), Scene.Player->GetVelocity().Size2D() < 1.f);
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFIntroDeathTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	{
		FIntroScene Scene;
		if (!SetUp(*this, Scene))
		{
			return false;
		}
		DamageDragon(Scene);
		SetHP(Scene.PlayerASC(), 0.f);
		Scene.Tick();
		TestTrue(TEXT("The hit's player died in the same frame: no intro"), Scene.Intro->GetPhase() == EBFIntroPhase::Done);
		Scene.Tick();
		TestTrue(FString::Printf(TEXT("The dragon wakes without it (in %s)"), *Scene.States()), Scene.IsIn(Awaken));
		TestFalse(TEXT("It waits for no intro any more"), Scene.DragonHas(BFGameplayTags::State_IntroPending));
		TestEqual(TEXT("The player keeps everything"), Scene.DescribePlayer(), PlayerHasEverything);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	{
		FIntroScene Scene;
		if (!SetUp(*this, Scene))
		{
			return false;
		}
		SetHP(*Scene.DragonASC, 0.f);
		Scene.Tick();
		TestTrue(TEXT("The blow killed the sleeping dragon: no intro"), Scene.Intro->GetPhase() == EBFIntroPhase::Done);
		TestTrue(TEXT("The player keeps the input"), Scene.Player->InputEnabled());
		TestTrue(FString::Printf(TEXT("The dragon is dead (in %s)"), *Scene.States()), Scene.IsIn(TEXT("Dead")));
		Scene.MovePlayer(NearDistance);
		Scene.TickFor(0.5f);
		TestTrue(TEXT("Coming near the dead dragon starts nothing"), Scene.Intro->GetPhase() == EBFIntroPhase::Done);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFIntroSkipTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	const FMoment Moments[] = {
		{ TEXT("Not skipped"), EBFIntroPhase::Ending, 0.f },
		{ TEXT("Skipped while the screen darkens"), EBFIntroPhase::FadingOut, 0.2f },
		{ TEXT("Skipped as the take lights up"), EBFIntroPhase::Playing, 0.1f },
		{ TEXT("Skipped while the dragon sleeps"), EBFIntroPhase::Playing, 1.5f },
		{ TEXT("Skipped just before the dragon wakes"), EBFIntroPhase::Playing, 2.95f },
		{ TEXT("Skipped at the eye"), EBFIntroPhase::Playing, 3.5f },
		{ TEXT("Skipped during the roar"), EBFIntroPhase::Playing, 9.f },
	};
	FString PlayerEnd;
	FString DragonEnd;
	for (const FMoment& Moment : Moments)
	{
		FIntroScene Scene;
		if (!SetUp(*this, Scene) || !RunTo(*this, Scene, Moment))
		{
			return false;
		}
		if (BFIntroRules::CanSkip(Moment.Phase))
		{
			const float FadeSeconds = Scene.Dragon->GetCombat()->GetSettings()->Intro->FadeSeconds;
			const float DarknessBefore = Scene.Intro->GetDarkness();
			TestTrue(FString::Printf(TEXT("%s: the skip works"), Moment.Name), Scene.Intro->TrySkip());
			TestFalse(FString::Printf(TEXT("%s: a second press does nothing"), Moment.Name), Scene.Intro->TrySkip());
			Scene.Tick();
			TestEqual(FString::Printf(TEXT("%s: the screen darkens at once, from what it was"), Moment.Name), Scene.Intro->GetDarkness(), DarknessBefore + TickSeconds / FadeSeconds, 0.001f);
			const float ToBlack = TickSeconds + Scene.TickTo(EBFIntroPhase::Black);
			TestEqual(FString::Printf(TEXT("%s: seconds until black"), Moment.Name), ToBlack, (1.f - DarknessBefore) * FadeSeconds, TimeTolerance);
		}
		int32 AttackFrames = 0;
		Scene.TickWhile([&]()
		{
			AttackFrames += Scene.DragonHas(BFGameplayTags::State_Attack) ? 1 : 0;
			return Scene.Intro->GetPhase() != EBFIntroPhase::FadingIn;
		});
		TestEqual(FString::Printf(TEXT("%s: the dragon attacks in no frame before the fight lights up"), Moment.Name), AttackFrames, 0);
		ExpectFightBegins(*this, Scene, Moment.Name);
		if (PlayerEnd.IsEmpty())
		{
			PlayerEnd = Scene.DescribePlayer();
			DragonEnd = Scene.DescribeDragon();
			AddInfo(FString::Printf(TEXT("The end: %s %s"), *PlayerEnd, *DragonEnd));
		}
		TestEqual(FString::Printf(TEXT("%s: the player's end"), Moment.Name), Scene.DescribePlayer(), PlayerEnd);
		TestEqual(FString::Printf(TEXT("%s: the dragon's end"), Moment.Name), Scene.DescribeDragon(), DragonEnd);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFIntroRetryBeforeTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	FIntroScene Scene;
	if (!SetUp(*this, Scene))
	{
		return false;
	}
	Scene.TickFor(0.5f);
	TestTrue(TEXT("The player has not met the dragon yet"), Scene.Intro->GetPhase() == EBFIntroPhase::Waiting && Scene.DragonHas(BFGameplayTags::State_IntroPending));
	Scene.World.Get()->GetSubsystem<UBFFightFlowSubsystem>()->StartRetry();
	TestTrue(TEXT("The retry ends the intro that has not begun"), Scene.Intro->GetPhase() == EBFIntroPhase::Done);
	TestFalse(TEXT("The dragon waits for no intro"), Scene.DragonHas(BFGameplayTags::State_IntroPending));
	Scene.TickFor(0.5f);
	TestTrue(FString::Printf(TEXT("The dragon sleeps after the retry (in %s)"), *Scene.States()), Scene.IsIn(Dormant));

	Scene.MovePlayer(NearDistance);
	Scene.Tick();
	Scene.Tick();
	TestTrue(FString::Printf(TEXT("Near, the dragon wakes at once (in %s)"), *Scene.States()), Scene.IsIn(Awaken));
	TestTrue(TEXT("It is engaged from then on, which shows its bar"), Scene.Dragon->GetCombat()->IsEngaged() && !Scene.Intro->HoldsTheFight());
	int32 IntroFrames = 0;
	float LastPosition = 0.f;
	const float Seconds = Scene.TickWhile([&]()
	{
		IntroFrames += Scene.Intro->GetPhase() != EBFIntroPhase::Done || !Scene.Player->InputEnabled() || Scene.Intro->GetCamera()->IsActive() ? 1 : 0;
		LastPosition = FMath::Max(LastPosition, Scene.AwakenSeconds());
		return Scene.IsIn(Awaken);
	});
	TestEqual(TEXT("The player has the control and the view in every frame of the awakening"), IntroFrames, 0);
	TestTrue(FString::Printf(TEXT("The awakening plays to its end (%.2f s, montage to %.2f s)"), Seconds, LastPosition), Seconds > 11.f && LastPosition > 11.f);
	TestTrue(FString::Printf(TEXT("The fight follows (in %s)"), *Scene.States()), Scene.IsIn(Phase1));
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFIntroRetryDuringTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	const FMoment Moments[] = {
		{ TEXT("Darkening"), EBFIntroPhase::FadingOut, 0.2f },
		{ TEXT("Asleep in the take"), EBFIntroPhase::Playing, 1.f },
		{ TEXT("Roaring in the take"), EBFIntroPhase::Playing, 8.f },
		{ TEXT("Black"), EBFIntroPhase::Black, 0.2f },
		{ TEXT("Lighting up"), EBFIntroPhase::FadingIn, 0.1f },
	};
	for (const FMoment& Moment : Moments)
	{
		FIntroScene Scene;
		if (!SetUp(*this, Scene) || !RunTo(*this, Scene, Moment))
		{
			return false;
		}
		Scene.World.Get()->GetSubsystem<UBFFightFlowSubsystem>()->StartRetry();
		TestTrue(FString::Printf(TEXT("%s: the retry ends the intro"), Moment.Name), Scene.Intro->GetPhase() == EBFIntroPhase::Done);
		TestEqual(FString::Printf(TEXT("%s: the player has everything back"), Moment.Name), Scene.DescribePlayer(), PlayerHasEverything);
		TestFalse(FString::Printf(TEXT("%s: the dragon has no tag of the intro"), Moment.Name),
			Scene.DragonHas(BFGameplayTags::State_IntroPending) || Scene.DragonHas(BFGameplayTags::State_HoldAttack));
		Scene.MovePlayer(FarDistance);
		Scene.TickFor(1.f);
		TestTrue(FString::Printf(TEXT("%s: the dragon sleeps (in %s)"), Moment.Name, *Scene.States()), Scene.IsIn(Dormant));
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

// Leaving the map or closing the game tears the world down in the middle of the intro. An error in the log fails the test.
bool FBFIntroWorldEndTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	const FMoment Moments[] = {
		{ TEXT("Darkening"), EBFIntroPhase::FadingOut, 0.2f },
		{ TEXT("Asleep in the take"), EBFIntroPhase::Playing, 1.f },
		{ TEXT("Roaring in the take"), EBFIntroPhase::Playing, 8.f },
		{ TEXT("Black"), EBFIntroPhase::Black, 0.2f },
	};
	for (const FMoment& Moment : Moments)
	{
		TStrongObjectPtr<UBFIntroSubsystem> Intro;
		{
			FIntroScene Scene;
			if (!SetUp(*this, Scene) || !RunTo(*this, Scene, Moment))
			{
				return false;
			}
			Intro.Reset(Scene.Intro);
		}
		TestTrue(FString::Printf(TEXT("%s: the intro ended with its world"), Moment.Name), Intro->GetPhase() == EBFIntroPhase::Done);
		TestTrue(FString::Printf(TEXT("%s: no sequence plays on"), Moment.Name), !Intro->GetCamera()->IsActive());
	}
	return true;
}

// The player ends up inside the dragon's body as the screen goes black, and is out of it as the fight lights up.
bool FBFIntroBodyTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	const auto Depth = [](const FIntroScene& Scene)
	{
		TArray<FBFPushBody> Bodies;
		Scene.Dragon->FindComponentByClass<UBFBossBodyPushOutComponent>()->GetBlockingBodies(Bodies);
		const UCapsuleComponent* Capsule = Scene.Player->GetCapsuleComponent();
		const FBFPushCapsule Shape{ Capsule->GetComponentLocation(), Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight_WithoutHemisphere() };
		float Deepest = 0.f;
		for (const FBFPushBody& Body : Bodies)
		{
			Deepest = FMath::Max(Deepest, BFBossBodyPushOutRules::PenetrationDepth(Body, Shape));
		}
		return Deepest;
	};
	const FVector Spots[] = { FVector(400.f, -450.f, 0.f), FVector(450.f, 400.f, 0.f), FVector(-600.f, 200.f, 0.f), FVector(-600.f, -200.f, 0.f), FVector(900.f, 0.f, 0.f),
		FVector(0.f, 500.f, 0.f) };
	int32 SpotsInside = 0;
	for (const FVector& Spot : Spots)
	{
		FIntroScene Scene;
		if (!SetUp(*this, Scene) || !RunTo(*this, Scene, { TEXT("The end of the take"), EBFIntroPhase::Ending, 0.f }))
		{
			return false;
		}
		Scene.TickTo(EBFIntroPhase::Black);
		// The stance changes to Phase1's in the next tick, whatever the player stands in.
		Scene.Player->SetActorLocation(Spot);
		Scene.Tick();
		const float AtBlack = Depth(Scene);
		SpotsInside += AtBlack > 1.f ? 1 : 0;
		Scene.TickTo(EBFIntroPhase::FadingIn);
		const float Left = Depth(Scene);
		const FVector End = Scene.Player->GetActorLocation();
		AddInfo(FString::Printf(TEXT("From %s: %.1f cm deep at black, %.1f cm as the fight lights up, at %s"), *Spot.ToCompactString(), AtBlack, Left, *End.ToCompactString()));
		TestTrue(FString::Printf(TEXT("From %s the player is out of the body as the fight lights up (%.1f cm deep)"), *Spot.ToCompactString(), Left), Left <= 1.f);
		TestEqual(FString::Printf(TEXT("From %s the push leaves the player on its height"), *Spot.ToCompactString()), End.Z, 0.0, 1.0);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	TestTrue(FString::Printf(TEXT("Some spots are inside the body as the screen is black (%d)"), SpotsInside), SpotsInside >= 2);
	return true;
}

// The assets of build_dragon_intro.py.
bool FBFIntroTakesTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	const UBFBossCombatSettings* Combat = LoadObject<UBFBossCombatSettings>(nullptr, CombatSettingsPath);
	const UBFBossIntroSettings* Settings = Combat ? Combat->Intro.Get() : nullptr;
	if (!TestNotNull(TEXT("DA_Dragon_Combat has an intro"), Settings) || !TestEqual(TEXT("Takes"), Settings->Takes.Num(), 4))
	{
		return false;
	}
	TestTrue(TEXT("The active take is one of them"), Settings->GetActiveTake() != nullptr);
	TestTrue(FString::Printf(TEXT("A fade takes 0.3 to 0.5 s (%.2f)"), Settings->FadeSeconds), Settings->FadeSeconds >= 0.3f && Settings->FadeSeconds <= 0.5f);
	float Shortest = MAX_flt;
	for (const FBFBossIntroTake& Take : Settings->Takes)
	{
		const FString Case = FString::Printf(TEXT("Take %s"), *Take.Name.ToString());
		const UMovieScene* MovieScene = Take.Sequence ? Take.Sequence->GetMovieScene() : nullptr;
		if (!TestNotNull(Case + TEXT(" has a sequence"), MovieScene))
		{
			continue;
		}
		const float Length = UBFIntroCameraPlayer::GetLengthSeconds(*Take.Sequence);
		const float Total = Settings->FadeSeconds + Length + Settings->BlackSeconds;
		Shortest = FMath::Min(Shortest, Total);
		TestTrue(FString::Printf(TEXT("%s gives the control back within 12 s (%.2f)"), *Case, Total), Total <= 12.f);
		const TOptional<float> Wake = UBFIntroCameraPlayer::FindMarkSeconds(*Take.Sequence, UBFIntroSubsystem::WakeMark);
		TestTrue(FString::Printf(TEXT("%s has its Wake mark after a sleeping cut and before its end (%.2f of %.2f s)"), *Case, Wake.Get(-1.f), Length),
			Wake.IsSet() && Wake.GetValue() > 0.5f && Wake.GetValue() < Length);

		const UMovieSceneCameraCutTrack* Track = Cast<UMovieSceneCameraCutTrack>(MovieScene->GetCameraCutTrack());
		if (!TestNotNull(Case + TEXT(" has a camera cut track"), Track))
		{
			continue;
		}
		TArray<TRange<FFrameNumber>> Cuts;
		for (const UMovieSceneSection* Section : Track->GetAllSections())
		{
			const UMovieSceneCameraCutSection* Cut = Cast<UMovieSceneCameraCutSection>(Section);
			TestTrue(Case + TEXT(": the cut has a camera"), Cut && Cut->GetCameraBindingID().GetGuid().IsValid());
			Cuts.Add(Section->GetRange());
		}
		Cuts.Sort([](const TRange<FFrameNumber>& A, const TRange<FFrameNumber>& B) { return A.GetLowerBoundValue() < B.GetLowerBoundValue(); });
		const TRange<FFrameNumber> Playback = MovieScene->GetPlaybackRange();
		FFrameNumber Next = Playback.GetLowerBoundValue();
		for (const TRange<FFrameNumber>& Cut : Cuts)
		{
			TestEqual(Case + TEXT(": a cut begins where the last one ends"), Cut.GetLowerBoundValue().Value, Next.Value);
			Next = Cut.GetUpperBoundValue();
		}
		TestTrue(Case + TEXT(": the cuts reach the end"), Next >= Playback.GetUpperBoundValue());

		if (Take.SkipsInAwaken())
		{
			const FFrameNumber SkipAt = Playback.GetLowerBoundValue() + MovieScene->GetTickResolution().AsFrameNumber(Wake.Get(0.f) + Take.AwakenSkipFromSeconds);
			TestTrue(Case + TEXT(": a cut hides the jump in the awakening"), Cuts.ContainsByPredicate([SkipAt](const TRange<FFrameNumber>& Cut)
			{
				return FMath::Abs(Cut.GetLowerBoundValue().Value - SkipAt.Value) <= 2;
			}));
		}
	}
	TestTrue(FString::Printf(TEXT("One take gives the control back within 8 s (%.2f)"), Shortest), Shortest <= 8.f);
	return true;
}

#endif
