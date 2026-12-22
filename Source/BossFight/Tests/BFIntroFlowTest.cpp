#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossAnimInstance.h"
#include "Boss/BFBossBodyPushOutComponent.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossIntroSettings.h"
#include "Camera/BFIntroCameraPlayer.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/CameraModifier_CameraShake.h"
#include "Camera/PlayerCameraManager.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageApplication.h"
#include "Components/StateTreeAIComponent.h"
#include "EngineUtils.h"
#include "GameplayCueNotify_Looping.h"
#include "GameplayEffect.h"
#include "LevelSequence.h"
#include "Misc/ScopeExit.h"
#include "MovieScene.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Player/BFIntroSubsystem.h"
#include "Player/BFPlayerController.h"
#include "Sections/MovieSceneCameraCutSection.h"
#include "Sections/MovieSceneCameraShakeSection.h"
#include "Tests/BFTestWorld.h"
#include "Tracks/MovieSceneCameraCutTrack.h"
#include "Tracks/MovieSceneCameraShakeTrack.h"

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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroEndForGoodTest, "BossFight.Intro.Flow.EndedAsTheDragonRises",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroWorldEndTest, "BossFight.Intro.Flow.WorldEndsDuringTheIntro",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroBodyTest, "BossFight.Intro.Flow.PlayerIsOutOfTheBody",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroEyesTest, "BossFight.Intro.Flow.EyesOpenBeforeTheBodyMoves",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroPupilsTest, "BossFight.Intro.Flow.PupilsStandUpright",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroPaceTest, "BossFight.Intro.Flow.AwakeningFollowsTheTake",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroRoarTest, "BossFight.Intro.Flow.RoarShakesTheTakeOnly",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFIntroTakesTest, "BossFight.Intro.Takes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFIntroFlowTestData
{
	const TCHAR* const PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const CombatSettingsPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Combat.DA_Dragon_Combat");
	const TCHAR* const DamageEffectClassPath = TEXT("/Game/_BossFight/Shared/GE_Damage.GE_Damage_C");
	const TCHAR* const AwakenMontageName = TEXT("AM_Dragon_Equip");
	const FName Dormant(TEXT("Dormant"));
	const FName Awaken(TEXT("Awaken"));
	const FName Phase1(TEXT("Phase1"));
	// The dragon on its four legs holds its head below this, from its capsule's centre.
	constexpr float RearedHeadHeight = 700.f;
	const FString PlayerHasEverything(TEXT("input=1 hidden=0 camera=0 fade=0 darkness=0.00"));
	constexpr float TickSeconds = 1.f / 60.f;
	// Two frames.
	constexpr float TimeTolerance = 2.f * TickSeconds + 0.001f;
	// The longest take, with its first fade and its black screen.
	constexpr float MaxSecondsToControl = 20.5f;
	// Longer than any intro.
	constexpr float MaxIntroSeconds = 30.f;
	// Out of reach of the intro (3500 cm), and in reach.
	constexpr float FarDistance = 5000.f;
	constexpr float NearDistance = 3300.f;

	const UBFBossIntroSettings* LoadIntro()
	{
		const UBFBossCombatSettings* Combat = LoadObject<UBFBossCombatSettings>(nullptr, CombatSettingsPath);
		return Combat ? Combat->Intro.Get() : nullptr;
	}

	// The times of a take's marks. A take without the eyes' marks begins its eye cut at its Wake.
	struct FTakeTimes
	{
		bool bHasEyes = false;
		float EyeCut = 0.f;
		float EyeCutEnd = 0.f;
		float EyesOpen = 0.f;
		float Wake = 0.f;
		float FullSpeed = 0.f;
		float Length = 0.f;

		explicit FTakeTimes(const FBFBossIntroTake& Take)
		{
			const ULevelSequence& Sequence = *Take.Sequence;
			const TOptional<float> Open = UBFIntroCameraPlayer::FindMarkSeconds(Sequence, UBFIntroSubsystem::EyesOpenMark);
			Wake = UBFIntroCameraPlayer::FindMarkSeconds(Sequence, UBFIntroSubsystem::WakeMark).Get(0.f);
			bHasEyes = Open.IsSet();
			EyesOpen = Open.Get(Wake);
			EyeCut = UBFIntroCameraPlayer::FindMarkSeconds(Sequence, UBFIntroSubsystem::EyeCutMark).Get(Wake);
			FullSpeed = UBFIntroCameraPlayer::FindMarkSeconds(Sequence, UBFIntroSubsystem::FullSpeedMark).Get(Wake);
			Length = UBFIntroCameraPlayer::GetLengthSeconds(Sequence);
			// The dragon wakes in the eye cut.
			const FFrameRate Ticks = Sequence.GetMovieScene()->GetTickResolution();
			EyeCutEnd = Length;
			for (const UMovieSceneSection* Cut : CastChecked<UMovieSceneCameraCutTrack>(Sequence.GetMovieScene()->GetCameraCutTrack())->GetAllSections())
			{
				const TRange<FFrameNumber> Range = Cut->GetRange();
				if (Range.Contains(Ticks.AsFrameNumber(Wake + 0.001)))
				{
					EyeCutEnd = static_cast<float>(Ticks.AsSeconds(Range.GetUpperBoundValue()));
				}
			}
		}
	};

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

		// How far the sleep's montage is from its end, or -1 when the dragon does not sleep.
		float SleepSecondsLeft() const
		{
			const UAnimInstance* AnimInstance = Dragon->GetMesh()->GetAnimInstance();
			const UAnimMontage* Montage = AnimInstance && IsIn(Dormant) ? AnimInstance->GetCurrentActiveMontage() : nullptr;
			return Montage ? Montage->GetPlayLength() - AnimInstance->Montage_GetPosition(Montage) : -1.f;
		}

		float AwakenRate() const
		{
			const UAnimInstance* AnimInstance = Dragon->GetMesh()->GetAnimInstance();
			const UAnimMontage* Montage = AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
			return Montage ? AnimInstance->Montage_GetPlayRate(Montage) : -1.f;
		}

		const UBFBossAnimInstance& Eyes() const { return *CastChecked<UBFBossAnimInstance>(Dragon->GetMesh()->GetAnimInstance()); }
		bool EyesAreTheClips() const { return Eyes().EyesOpenAlpha == 0.f && Eyes().EyeLookRotation.IsZero(); }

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

	// The burst of the roar in the awakening's montage.
	constexpr float RoarBurstMontageSeconds = 6.3f;

	// The cues of the roar that are active, by name. The tests draw nothing, so there are no particles to look at.
	FString RoarCues(const FIntroScene& Scene)
	{
		TArray<FString> Names;
		for (TActorIterator<AGameplayCueNotify_Looping> It(Scene.World.Get()); It; ++It)
		{
			if (!It->bInRecycleQueue && (It->GameplayCueTag == BFGameplayTags::GameplayCue_Dragon_IntroRoarWave || It->GameplayCueTag == BFGameplayTags::GameplayCue_Dragon_IntroRoarDust))
			{
				Names.Add(It->GameplayCueTag.ToString());
			}
		}
		Names.Sort();
		return FString::Join(Names, TEXT(" "));
	}

	// How far the shake turns the view of a camera of the take from where the camera is, in degrees.
	float TakeShake(const FIntroScene& Scene)
	{
		float Largest = 0.f;
		for (TActorIterator<ACameraActor> It(Scene.World.Get()); It; ++It)
		{
			UCameraComponent* Camera = It->GetCameraComponent();
			FMinimalViewInfo View;
			Camera->GetCameraView(0.f, View);
			Largest = FMath::Max(Largest, static_cast<float>(FMath::RadiansToDegrees(View.Rotation.Quaternion().AngularDistance(Camera->GetComponentQuat()))));
		}
		return Largest;
	}

	int32 PlayerShakes(const FIntroScene& Scene)
	{
		TArray<FActiveCameraShakeInfo> Shakes;
		if (const UCameraModifier_CameraShake* Modifier = Cast<UCameraModifier_CameraShake>(
			Scene.Controller->PlayerCameraManager->FindCameraModifierByClass(UCameraModifier_CameraShake::StaticClass())))
		{
			Modifier->GetActiveCameraShakes(Shakes);
		}
		return Shakes.Num();
	}

	void ExpectNothingOfTheRoar(FAutomationTestBase& Test, const FIntroScene& Scene, const FString& Case)
	{
		Test.TestEqual(Case + TEXT(": the roar's cues"), RoarCues(Scene), FString());
		Test.TestEqual(Case + TEXT(": the shakes of the player's camera"), PlayerShakes(Scene), 0);
	}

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
		Scene.Dragon->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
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
		const float Resume = Scene.Dragon->GetCombat()->GetSettings()->Intro->ResumeAwakenAtSeconds;
		Test.TestTrue(FString::Printf(TEXT("%s: the dragon is still in Awaken (in %s)"), *Case, *Scene.States()), Scene.IsIn(Awaken));
		Test.TestEqual(Case + TEXT(": the time of the awakening"), Scene.AwakenSeconds(), Resume, TimeTolerance);
		Test.TestEqual(Case + TEXT(": the speed of the awakening"), Scene.AwakenRate(), 1.f);
		const float Head = Scene.Dragon->GetMesh()->GetBoneLocation(TEXT("Head")).Z - Scene.Dragon->GetActorLocation().Z;
		Test.TestTrue(FString::Printf(TEXT("%s: the dragon roars on its hind legs (its head %.0f cm up)"), *Case, Head), Head > RearedHeadHeight);
		Test.TestTrue(Case + TEXT(": the eyes are the clip's"), Scene.EyesAreTheClips());
		Test.TestFalse(Case + TEXT(": the dragon does not attack yet"), Scene.DragonHas(BFGameplayTags::State_Attack));
		Test.TestFalse(Case + TEXT(": the dragon waits for no intro any more"), Scene.DragonHas(BFGameplayTags::State_IntroPending));
		Test.TestTrue(Case + TEXT(": the player hears input"), Scene.Player->InputEnabled());
		Test.TestFalse(Case + TEXT(": the player shows"), Scene.Player->IsHidden());
		Test.TestTrue(FString::Printf(TEXT("%s: the take's camera is gone (%s)"), *Case, *Scene.DescribePlayer()), !Scene.Intro->GetCamera()->IsActive());
	}

	// From the fight's lighting up on: the dragon plays its awakening to the end, and only then attacks. A blow in between hurts it.
	void ExpectTheRestOfTheAwakening(FAutomationTestBase& Test, FIntroScene& Scene, const FString& Case)
	{
		UAbilitySystemComponent& PlayerASC = Scene.PlayerASC();
		const float HP = Scene.DragonASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
		const EBFAttackHitResult Hit = BFDamageApplication::ApplyAttackDamage(PlayerASC, *Scene.DragonASC, LoadClass<UGameplayEffect>(nullptr, DamageEffectClassPath),
			*NewObject<UBFAttackDefinition>(), 1.f, nullptr);
		const float HurtHP = Scene.DragonASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
		Test.TestTrue(FString::Printf(TEXT("%s: a blow hurts the roaring dragon (HP %.0f to %.0f)"), *Case, HP, HurtHP), Hit == EBFAttackHitResult::Hit && HurtHP < HP);
		Scene.PlayerASC().AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
		Scene.PlayerASC().AbilityInputTagReleased(BFGameplayTags::InputTag_Attack_Light);
		Test.TestTrue(Case + TEXT(": the player can attack meanwhile"), PlayerASC.HasMatchingGameplayTag(BFGameplayTags::State_Attack));

		int32 AttackFrames = 0;
		float LastAwaken = Scene.AwakenSeconds();
		float LargestStep = 0.f;
		const float Awake = Scene.TickWhile([&]()
		{
			const bool bAwakening = Scene.IsIn(Awaken);
			AttackFrames += bAwakening && Scene.DragonHas(BFGameplayTags::State_Attack) ? 1 : 0;
			if (const float Seconds = Scene.AwakenSeconds(); bAwakening && Seconds >= 0.f)
			{
				LargestStep = FMath::Max(LargestStep, FMath::Abs(Seconds - LastAwaken));
				LastAwaken = Seconds;
			}
			return bAwakening;
		});
		Test.TestEqual(Case + TEXT(": the dragon attacks in no frame of the awakening"), AttackFrames, 0);
		Test.TestTrue(FString::Printf(TEXT("%s: the awakening jumps nowhere (largest step %.3f s)"), *Case, LargestStep), LargestStep <= 2.f * TickSeconds);
		Test.TestTrue(FString::Printf(TEXT("%s: it plays to its end (montage to %.2f s, %.2f s after the fight lit up)"), *Case, LastAwaken, Awake), LastAwaken > 11.f);
		Test.TestTrue(FString::Printf(TEXT("%s: the fight follows (in %s)"), *Case, *Scene.States()), Scene.IsIn(Phase1));
		Test.TestTrue(Case + TEXT(": the roar is on cooldown then"), Scene.DragonHas(BFGameplayTags::Cooldown_Dragon_Roar));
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
	TestTrue(FString::Printf(TEXT("The intro gives the control back within %.0f s (%.3f s)"), MaxSecondsToControl, Total), Total <= MaxSecondsToControl);
	TestFalse(TEXT("The last fade cannot be skipped"), Scene.Intro->TrySkip());

	ExpectTheRestOfTheAwakening(*this, Scene, TEXT("After the intro"));
	TestTrue(TEXT("The intro is over by then"), Scene.Intro->GetPhase() == EBFIntroPhase::Done);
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
	const FTakeTimes Times(*Settings.GetActiveTake());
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
	TestEqual(TEXT("The take begins at the cut to the dragon's eye"), Scene.Intro->GetCamera()->GetSeconds(), Times.EyeCut, TimeTolerance);
	TestTrue(TEXT("The active take has the eye open before the dragon wakes"), Times.bHasEyes);
	TestEqual(TEXT("The eyes are shut then"), Scene.Eyes().EyesOpenAlpha, 0.f);
	const float Asleep = Scene.TickWhile([&Scene]() { return Scene.IsIn(Dormant); });
	TestEqual(TEXT("The dragon wakes at the take's mark"), Asleep, Times.Wake - Times.EyeCut, TimeTolerance);
	TestEqual(TEXT("The eyes are open then"), Scene.Eyes().EyesOpenAlpha, 1.f);
	TestTrue(FString::Printf(TEXT("It wakes into the start of the awakening (in %s, montage at %.3f s)"), *Scene.States(), Scene.AwakenSeconds()),
		Scene.IsIn(Awaken) && Scene.AwakenSeconds() >= 0.f && Scene.AwakenSeconds() < TimeTolerance);
	const float Total = FadeOut + Asleep + Scene.TickTo(EBFIntroPhase::FadingIn);
	AddInfo(FString::Printf(TEXT("Seconds from the hit until the player has the control: %.3f"), Total));
	TestEqual(TEXT("The intro is shorter by the sleeping cuts"), Total,
		Settings.FadeSeconds + Times.Length - Times.EyeCut + Settings.BlackSeconds, 2.f * TimeTolerance);
	ExpectFightBegins(*this, Scene, TEXT("After a hit"));
	ExpectTheRestOfTheAwakening(*this, Scene, TEXT("After a hit"));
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

	const FTakeTimes Times(*LoadIntro()->GetActiveTake());
	const FMoment Moments[] = {
		{ TEXT("Not skipped"), EBFIntroPhase::Ending, 0.f },
		{ TEXT("Skipped while the screen darkens"), EBFIntroPhase::FadingOut, 0.2f },
		{ TEXT("Skipped as the take lights up"), EBFIntroPhase::Playing, 0.1f },
		{ TEXT("Skipped while the dragon sleeps"), EBFIntroPhase::Playing, 0.5f * Times.EyeCut },
		{ TEXT("Skipped at the shut eye"), EBFIntroPhase::Playing, Times.EyesOpen - 0.1f },
		{ TEXT("Skipped at the open eye"), EBFIntroPhase::Playing, Times.EyesOpen + 0.6f },
		{ TEXT("Skipped just before the dragon wakes"), EBFIntroPhase::Playing, Times.Wake - 0.05f },
		{ TEXT("Skipped as the dragon rises"), EBFIntroPhase::Playing, 0.5f * (Times.Wake + Times.FullSpeed) },
		{ TEXT("Skipped during the roar"), EBFIntroPhase::Playing, Times.FullSpeed + 2.f },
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
		ExpectNothingOfTheRoar(*this, Scene, Moment.Name);
		if (PlayerEnd.IsEmpty())
		{
			PlayerEnd = Scene.DescribePlayer();
			DragonEnd = Scene.DescribeDragon();
			AddInfo(FString::Printf(TEXT("The end: %s %s"), *PlayerEnd, *DragonEnd));
		}
		TestEqual(FString::Printf(TEXT("%s: the player's end"), Moment.Name), Scene.DescribePlayer(), PlayerEnd);
		TestEqual(FString::Printf(TEXT("%s: the dragon's end"), Moment.Name), Scene.DescribeDragon(), DragonEnd);
		ExpectTheRestOfTheAwakening(*this, Scene, Moment.Name);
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
	int32 RoarFrames = 0;
	float LastPosition = 0.f;
	const float Seconds = Scene.TickWhile([&]()
	{
		IntroFrames += Scene.Intro->GetPhase() != EBFIntroPhase::Done || !Scene.Player->InputEnabled() || Scene.Intro->GetCamera()->IsActive() ? 1 : 0;
		LastPosition = FMath::Max(LastPosition, Scene.AwakenSeconds());
		RoarFrames += RoarCues(Scene).IsEmpty() && PlayerShakes(Scene) == 0 ? 0 : 1;
		return Scene.IsIn(Awaken);
	});
	TestEqual(TEXT("The player has the control and the view in every frame of the awakening"), IntroFrames, 0);
	TestEqual(TEXT("The roar without an intro has none of the intro's effects, in frames"), RoarFrames, 0);
	TestTrue(FString::Printf(TEXT("The awakening plays to its end (%.2f s, montage to %.2f s)"), Seconds, LastPosition), Seconds > 11.f && LastPosition > 11.f);
	TestTrue(FString::Printf(TEXT("The fight follows (in %s)"), *Scene.States()), Scene.IsIn(Phase1));
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

bool FBFIntroRetryDuringTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	const FBFBossIntroTake& Take = *LoadIntro()->GetActiveTake();
	const FTakeTimes Times(Take);
	if (!TestFalse(TEXT("The active take has cues"), Take.Cues.IsEmpty()))
	{
		return false;
	}
	const float AllCuesOn = Take.Cues.Last().Seconds + 0.2f;
	const FMoment Moments[] = {
		{ TEXT("Darkening"), EBFIntroPhase::FadingOut, 0.2f },
		{ TEXT("Asleep in the take"), EBFIntroPhase::Playing, 1.f },
		{ TEXT("At the open eye"), EBFIntroPhase::Playing, Times.EyesOpen + 0.6f },
		{ TEXT("Rising in the take"), EBFIntroPhase::Playing, Times.Wake + 1.f },
		{ TEXT("Just before the roar"), EBFIntroPhase::Playing, Times.FullSpeed + 1.f },
		{ TEXT("Roaring in the take"), EBFIntroPhase::Playing, AllCuesOn },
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
		if (Moment.Seconds == AllCuesOn)
		{
			TestEqual(FString::Printf(TEXT("%s: the roar's cues before the retry"), Moment.Name), RoarCues(Scene),
				FString(TEXT("GameplayCue.Dragon.IntroRoarDust GameplayCue.Dragon.IntroRoarWave")));
			TestTrue(FString::Printf(TEXT("%s: the take's camera shakes before the retry"), Moment.Name), TakeShake(Scene) > 0.f);
		}
		Scene.World.Get()->GetSubsystem<UBFFightFlowSubsystem>()->StartRetry();
		TestTrue(FString::Printf(TEXT("%s: the retry ends the intro"), Moment.Name), Scene.Intro->GetPhase() == EBFIntroPhase::Done);
		TestEqual(FString::Printf(TEXT("%s: the player has everything back"), Moment.Name), Scene.DescribePlayer(), PlayerHasEverything);
		TestFalse(FString::Printf(TEXT("%s: the dragon has no tag of the intro"), Moment.Name),
			Scene.DragonHas(BFGameplayTags::State_IntroPending));
		ExpectNothingOfTheRoar(*this, Scene, Moment.Name);
		Scene.MovePlayer(FarDistance);
		Scene.TickFor(1.f);
		TestTrue(FString::Printf(TEXT("%s: the dragon sleeps (in %s)"), Moment.Name, *Scene.States()), Scene.IsIn(Dormant));
		TestTrue(FString::Printf(TEXT("%s: its eyes are the clip's"), Moment.Name), Scene.EyesAreTheClips());
		Scene.MovePlayer(NearDistance);
		Scene.Tick();
		Scene.Tick();
		TestTrue(FString::Printf(TEXT("%s: near, it wakes without an intro (in %s)"), Moment.Name, *Scene.States()), Scene.IsIn(Awaken) && Scene.Intro->GetPhase() == EBFIntroPhase::Done);
		TestEqual(FString::Printf(TEXT("%s: the speed of the awakening after the retry"), Moment.Name), Scene.AwakenRate(), 1.f);
		TestTrue(FString::Printf(TEXT("%s: the awakening after the retry plays from its start (%.3f s)"), Moment.Name, Scene.AwakenSeconds()),
			Scene.AwakenSeconds() >= 0.f && Scene.AwakenSeconds() < TimeTolerance);
		// The dragon that met the player in the take roars again, now without the take.
		int32 RoarFrames = 0;
		Scene.TickWhile([&]()
		{
			RoarFrames += RoarCues(Scene).IsEmpty() && PlayerShakes(Scene) == 0 ? 0 : 1;
			return Scene.AwakenSeconds() >= 0.f && Scene.AwakenSeconds() < RoarBurstMontageSeconds + 1.f;
		});
		TestTrue(FString::Printf(TEXT("%s: the roar comes again (%.2f s)"), Moment.Name, Scene.AwakenSeconds()), Scene.AwakenSeconds() > RoarBurstMontageSeconds);
		TestEqual(FString::Printf(TEXT("%s: the roar after the retry has none of the intro's effects, in frames"), Moment.Name), RoarFrames, 0);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFIntroEndForGoodTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	const FBFBossIntroTake& Take = *LoadIntro()->GetActiveTake();
	const FTakeTimes Times(Take);
	FIntroScene Scene;
	if (!SetUp(*this, Scene) || !RunTo(*this, Scene, { TEXT("Rising in the take"), EBFIntroPhase::Playing, 0.5f * (Times.Wake + Times.FullSpeed) }))
	{
		return false;
	}
	const float Seconds = Scene.AwakenSeconds();
	TestTrue(FString::Printf(TEXT("The take slows the awakening down (at %.2f s, rate %.2f)"), Seconds, Scene.AwakenRate()), Seconds > 0.f && Take.AwakenPlayRate < 1.f && Scene.AwakenRate() == Take.AwakenPlayRate);
	Scene.Intro->EndForGood();
	TestTrue(TEXT("The intro is over"), Scene.Intro->GetPhase() == EBFIntroPhase::Done);
	TestEqual(TEXT("The awakening goes on at its own speed"), Scene.AwakenRate(), 1.f);
	TestEqual(TEXT("It goes on from where it was"), Scene.AwakenSeconds(), Seconds);
	TestTrue(TEXT("The eyes are the clip's"), Scene.EyesAreTheClips());
	ExpectTheRestOfTheAwakening(*this, Scene, TEXT("Ended as the dragon rises"));
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

// Leaving the map or closing the game tears the world down in the middle of the intro. An error in the log fails the test.
bool FBFIntroWorldEndTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	const FMoment Moments[] = {
		{ TEXT("Darkening"), EBFIntroPhase::FadingOut, 0.2f },
		{ TEXT("Asleep in the take"), EBFIntroPhase::Playing, 1.f },
		{ TEXT("Roaring in the take"), EBFIntroPhase::Playing, FTakeTimes(*LoadIntro()->GetActiveTake()).FullSpeed + 1.f },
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

// The player stands inside the dragon's body as the screen goes black, and is out of it as the fight lights up. A player who then stands
// where the front feet come down is out of the body as the awakening ends.
bool FBFIntroBodyTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	const auto PlayerShape = [](const FIntroScene& Scene, const FVector& Spot)
	{
		const UCapsuleComponent* Capsule = Scene.Player->GetCapsuleComponent();
		return FBFPushCapsule{ Spot, Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight_WithoutHemisphere() };
	};
	const auto Bodies = [](const FIntroScene& Scene)
	{
		TArray<FBFPushBody> Out;
		Scene.Dragon->FindComponentByClass<UBFBossBodyPushOutComponent>()->GetBlockingBodies(Out);
		return Out;
	};
	const auto Depth = [&](const FIntroScene& Scene, const FVector& Spot)
	{
		float Deepest = 0.f;
		for (const FBFPushBody& Body : Bodies(Scene))
		{
			Deepest = FMath::Max(Deepest, BFBossBodyPushOutRules::PenetrationDepth(Body, PlayerShape(Scene, Spot)));
		}
		return Deepest;
	};
	// Places on the player's height that the dragon fills now, apart from each other.
	const auto FilledSpots = [&](const FIntroScene& Scene, float MinX)
	{
		TArray<FVector> Spots;
		for (const FBFPushBody& Body : Bodies(Scene))
		{
			FVector Spot = Body.Start.Z < Body.End.Z ? Body.Start : Body.End;
			Spot.Z = Scene.Player->GetActorLocation().Z;
			if (Spot.X >= MinX && Depth(Scene, Spot) > 20.f && !Spots.ContainsByPredicate([&Spot](const FVector& Other) { return FVector::Dist2D(Spot, Other) < 250.f; }))
			{
				Spots.Add(Spot);
			}
		}
		return Spots;
	};

	TArray<FVector> RearedSpots;
	TArray<FVector> LandedSpots;
	{
		FIntroScene Scene;
		if (!SetUp(*this, Scene) || !RunTo(*this, Scene, { TEXT("The black screen"), EBFIntroPhase::Black, 2.f * TickSeconds }))
		{
			return false;
		}
		RearedSpots = FilledSpots(Scene, -MAX_flt);
		Scene.TickTo(EBFIntroPhase::FadingIn);
		Scene.TickWhile([&Scene]() { return Scene.IsIn(Awaken); });
		LandedSpots = FilledSpots(Scene, 0.f);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	TestTrue(FString::Printf(TEXT("The roaring dragon fills places on the player's height (%d)"), RearedSpots.Num()), RearedSpots.Num() >= 2);
	TestTrue(FString::Printf(TEXT("The dragon that landed fills places in front (%d)"), LandedSpots.Num()), LandedSpots.Num() >= 2);

	for (const FVector& Spot : RearedSpots)
	{
		FIntroScene Scene;
		if (!SetUp(*this, Scene) || !RunTo(*this, Scene, { TEXT("The end of the take"), EBFIntroPhase::Ending, 0.f }))
		{
			return false;
		}
		Scene.TickTo(EBFIntroPhase::Black);
		Scene.Player->SetActorLocation(Spot);
		Scene.TickTo(EBFIntroPhase::FadingIn);
		const FVector End = Scene.Player->GetActorLocation();
		const float Left = Depth(Scene, End);
		AddInfo(FString::Printf(TEXT("From %s: %.1f cm deep as the fight lights up, at %s"), *Spot.ToCompactString(), Left, *End.ToCompactString()));
		TestTrue(FString::Printf(TEXT("From %s the player is out of the body as the fight lights up (%.1f cm deep)"), *Spot.ToCompactString(), Left), Left <= 1.f);
		TestEqual(FString::Printf(TEXT("From %s the push leaves the player on its height"), *Spot.ToCompactString()), End.Z, 0.0, 1.0);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	for (const FVector& Spot : LandedSpots)
	{
		FIntroScene Scene;
		if (!SetUp(*this, Scene) || !RunTo(*this, Scene, { TEXT("The fight lights up"), EBFIntroPhase::FadingIn, 0.f }))
		{
			return false;
		}
		Scene.Player->SetActorLocation(Spot);
		Scene.TickWhile([&Scene]() { return Scene.IsIn(Awaken); });
		const FVector End = Scene.Player->GetActorLocation();
		const float Left = Depth(Scene, End);
		AddInfo(FString::Printf(TEXT("Under the landing at %s: %.1f cm deep as the awakening ends, at %s"), *Spot.ToCompactString(), Left, *End.ToCompactString()));
		TestTrue(FString::Printf(TEXT("Under the landing at %s the player is out of the body as the awakening ends (%.1f cm deep)"), *Spot.ToCompactString(), Left), Left <= 1.f);
		TestEqual(FString::Printf(TEXT("Under the landing at %s the push leaves the player on its height"), *Spot.ToCompactString()), End.Z, 0.0, 1.0);
		Scene.Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

namespace BFIntroFlowTestData
{
	struct FEye
	{
		const TCHAR* Bone;
		const TCHAR* OtherEye;
		// The length of the pupil's slit in the bone's space, as measured on the mesh.
		FVector Slit;
	};
	// A slit that has lost its roll leans by 50 degrees and more.
	constexpr float MaxPupilLean = 30.f;
	const FEye RightEye = { TEXT("Eye_r"), TEXT("Eye_l"), FVector(-0.762, 0.249, 0.597) };
	const FEye LeftEye = { TEXT("Eye_l"), TEXT("Eye_r"), FVector(0.772, -0.195, -0.605) };

	// Where the eyes are looked at from: out of the eye's side of the head, and towards the nose.
	struct FEyeView
	{
		float Side;
		float Ahead;
	};
	// The camera of the eye cut, and a player in front of the dragon. From the very side a forward eye shows no difference between a slit
	// that stands and one that lies.
	constexpr FEyeView FromTheEyeCut = { 0.95f, 0.35f };
	constexpr FEyeView FromTheFront = { 0.6f, 0.8f };

	// How far the slit of the pupil leans on the screen from the upright, in degrees. A level view: against the world's up. Else the up of the
	// head, which may hang to a side.
	float PupilLean(const FIntroScene& Scene, const FEye& Eye, const FEyeView& From, bool bLevelView)
	{
		const USkeletalMeshComponent* Mesh = Scene.Dragon->GetMesh();
		const FVector Right = Mesh->GetSocketLocation(TEXT("Eye_r"));
		const FVector Left = Mesh->GetSocketLocation(TEXT("Eye_l"));
		const FVector Nose = 0.5 * (Mesh->GetSocketLocation(TEXT("Nose_r")) + Mesh->GetSocketLocation(TEXT("Nose_l")));
		const FVector Side = (Mesh->GetSocketLocation(Eye.Bone) - Mesh->GetSocketLocation(Eye.OtherEye)).GetSafeNormal();
		const FVector Ahead = FVector::VectorPlaneProject(Nose - 0.5 * (Right + Left), Side).GetSafeNormal();
		const FVector Up = bLevelView ? FVector::UpVector : (Ahead ^ (Right - Left)).GetSafeNormal();
		const FVector View = FVector::VectorPlaneProject(From.Side * Side + From.Ahead * Ahead, Up).GetSafeNormal();
		const FVector Slit = FVector::VectorPlaneProject(Mesh->GetSocketTransform(Eye.Bone).TransformVectorNoScale(Eye.Slit), View).GetSafeNormal();
		return static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Min(FMath::Abs(Slit | Up), 1.0))));
	}

	// Plays each take of the intro in a scene of its own, in place of the active one.
	void ForEachTake(FAutomationTestBase& Test, TFunctionRef<void(FIntroScene&, const FBFBossIntroTake&, const FString&)> Watch)
	{
		UBFBossIntroSettings* Settings = const_cast<UBFBossIntroSettings*>(LoadIntro());
		const int32 ActiveTake = Settings->ActiveTake;
		ON_SCOPE_EXIT { Settings->ActiveTake = ActiveTake; };
		for (int32 Index = 0; Index < Settings->Takes.Num(); ++Index)
		{
			Settings->ActiveTake = Index;
			FIntroScene Scene;
			if (!SetUp(Test, Scene))
			{
				return;
			}
			Scene.MovePlayer(NearDistance);
			Scene.Tick();
			Scene.TickTo(EBFIntroPhase::Playing);
			Watch(Scene, Settings->Takes[Index], FString::Printf(TEXT("Take %s"), *Settings->Takes[Index].Name.ToString()));
			Scene.Tree->StopLogic(TEXT("Test end"));
		}
	}
}

// Reads the eyelid and the eyeball the game shows, so the anim graph is in the test too.
bool FBFIntroEyesTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	int32 TakesWithEyes = 0;
	ForEachTake(*this, [this, &TakesWithEyes](FIntroScene& Scene, const FBFBossIntroTake& Take, const FString& Case)
	{
		const FTakeTimes Times(Take);
		if (!Times.bHasEyes)
		{
			return;
		}
		++TakesWithEyes;
		// The clip's eyes are as open at this time of the awakening as the open eyes of the sleep are.
		constexpr float ClipOpenSeconds = 2.f;
		struct FFrame
		{
			float Seconds;
			float AwakenSeconds;
			bool bDormant;
			FTransform Lid;
			FQuat Eye;
			FVector Head;
			FRotator Look;
			float PupilLean;
		};
		TArray<FFrame> Frames;
		const USkeletalMeshComponent* Mesh = Scene.Dragon->GetMesh();
		Scene.TickWhile([&]() { return Scene.Intro->GetCamera()->GetSeconds() < Times.EyeCut + TickSeconds; });
		Scene.TickWhile([&]()
		{
			Frames.Add({ Scene.Intro->GetCamera()->GetSeconds(), Scene.AwakenSeconds(), Scene.IsIn(Dormant), Mesh->GetSocketTransform(TEXT("Eyelid_Up_r"), RTS_ParentBoneSpace),
				Mesh->GetSocketTransform(TEXT("Eye_r"), RTS_ParentBoneSpace).GetRotation(), Mesh->GetSocketLocation(TEXT("Head")),
				Scene.Eyes().EyeLookRotation, PupilLean(Scene, RightEye, FromTheEyeCut, true) });
			return Scene.AwakenSeconds() < ClipOpenSeconds + 0.5f;
		});

		// How far the lid is from its shut place.
		const auto Opening = [&Frames](const FFrame& Frame)
		{
			return static_cast<float>(FVector::Dist(Frame.Lid.GetLocation(), Frames[0].Lid.GetLocation()) + FMath::RadiansToDegrees(Frame.Lid.GetRotation().AngularDistance(Frames[0].Lid.GetRotation())));
		};
		const int32 WakeFrame = Frames.IndexOfByPredicate([](const FFrame& Frame) { return Frame.AwakenSeconds >= 0.f; });
		if (!TestTrue(Case + TEXT(": the dragon wakes after its eye cut has begun"), WakeFrame > 1))
		{
			return;
		}
		const float Open = Opening(Frames[WakeFrame - 1]);
		TestTrue(FString::Printf(TEXT("%s: the eyelid moves (%.1f)"), *Case, Open), Open > 5.f);
		const int32 LastShut = Frames.FindLastByPredicate([&](const FFrame& Frame) { return Frame.Seconds < Frames[WakeFrame].Seconds && Opening(Frame) < 0.01f * Open; });
		const int32 FirstOpen = Frames.IndexOfByPredicate([&](const FFrame& Frame) { return Opening(Frame) > 0.99f * Open; });
		const float WakeSeconds = Frames[WakeFrame].Seconds;
		const float OpenSeconds = Frames[FirstOpen].Seconds;
		AddInfo(FString::Printf(TEXT("%s: eyes shut until %.3f, open at %.3f, body moves at %.3f"), *Case, LastShut == INDEX_NONE ? -1.f : Frames[LastShut].Seconds, OpenSeconds, WakeSeconds));
		TestTrue(Case + TEXT(": the eyes open within 0.2 s"), LastShut != INDEX_NONE && OpenSeconds - Frames[LastShut].Seconds <= 0.2f);
		TestTrue(Case + TEXT(": the open eyes show for more than 0.5 s before the body moves"), WakeSeconds - OpenSeconds > 0.5f);

		float LeastOpen = MAX_flt;
		float SleepSway = 0.f;
		float WakeStep = 0.f;
		TArray<TPair<float, float>> Darts;
		float EyeStepAfterDarts = 0.f;
		float LookAfterEyeCut = -1.f;
		for (int32 Index = 1; Index < Frames.Num(); ++Index)
		{
			const FFrame& Frame = Frames[Index];
			const FFrame& Last = Frames[Index - 1];
			TestEqual(FString::Printf(TEXT("%s: the dragon sleeps until the body moves (%.3f s)"), *Case, Frame.Seconds), Frame.bDormant, Index < WakeFrame);
			if (Index >= FirstOpen && Frame.AwakenSeconds < ClipOpenSeconds)
			{
				LeastOpen = FMath::Min(LeastOpen, Opening(Frame) / Open);
			}
			const float HeadStep = static_cast<float>(FVector::Dist(Frame.Head, Last.Head));
			SleepSway = Index < WakeFrame ? FMath::Max(SleepSway, HeadStep) : SleepSway;
			WakeStep = Index == WakeFrame ? HeadStep : WakeStep;
			const float EyeStep = FMath::RadiansToDegrees(static_cast<float>(Frame.Eye.AngularDistance(Last.Eye)));
			if (Frame.Seconds > Times.EyeCutEnd)
			{
				LookAfterEyeCut = Frame.Seconds > Times.EyeCutEnd + 0.1f ? FMath::Max(LookAfterEyeCut, static_cast<float>(FMath::RadiansToDegrees(Frame.Look.Quaternion().AngularDistance(FQuat::Identity)))) : LookAfterEyeCut;
			}
			else if (Index >= WakeFrame - 1)
			{
				EyeStepAfterDarts = FMath::Max(EyeStepAfterDarts, EyeStep);
			}
			// The shut lids hide the eyeballs' first turn.
			else if (EyeStep > 0.1f && Index > FirstOpen)
			{
				if (Darts.IsEmpty() || Last.Seconds > Darts.Last().Value + 0.5f * TickSeconds)
				{
					Darts.Emplace(Last.Seconds, Last.Seconds);
				}
				Darts.Last().Value = Frame.Seconds;
			}
		}
		TestTrue(FString::Printf(TEXT("%s: the open eyes never shut again (%.3f of open)"), *Case, LeastOpen), LeastOpen > 0.98f);
		const float Lean = Frames[WakeFrame - 1].PupilLean;
		AddInfo(FString::Printf(TEXT("%s: the pupil leans %.1f degrees"), *Case, Lean));
		TestTrue(FString::Printf(TEXT("%s: the pupil stands upright as the eye looks at the camera (leans %.1f degrees)"), *Case, Lean), Lean < MaxPupilLean);
		TestTrue(FString::Printf(TEXT("%s: the sleeping body only breathes (%.2f cm a frame)"), *Case, SleepSway), SleepSway < 1.f);
		TestTrue(FString::Printf(TEXT("%s: the pose does not jump as the body begins to move (%.2f cm)"), *Case, WakeStep), WakeStep < 2.f);
		TestTrue(FString::Printf(TEXT("%s: the eyeballs do not jump as the body moves (%.3f degrees)"), *Case, EyeStepAfterDarts), EyeStepAfterDarts < 0.1f);
		// The look at the eye cut's camera shows the rim of the eyeball to the other cameras.
		TestTrue(FString::Printf(TEXT("%s: the eyeballs are back where the clip has them after the eye cut (%.3f degrees)"), *Case, LookAfterEyeCut), LookAfterEyeCut >= 0.f && LookAfterEyeCut < 0.1f);
		if (TestEqual(Case + TEXT(": the eyeballs dart aside and then to the camera"), Darts.Num(), 2))
		{
			AddInfo(FString::Printf(TEXT("%s: darts %.3f-%.3f and %.3f-%.3f"), *Case, Darts[0].Key, Darts[0].Value, Darts[1].Key, Darts[1].Value));
			TestTrue(Case + TEXT(": the eyeballs rest for more than 0.2 s once the eyes are open"), Darts[0].Key - OpenSeconds > 0.2f);
			TestTrue(Case + TEXT(": a dart takes no more than 0.1 s"), Darts[0].Value - Darts[0].Key <= 0.1f && Darts[1].Value - Darts[1].Key <= 0.1f);
			TestTrue(Case + TEXT(": the eyes look at the camera for more than 0.4 s before the body moves"), WakeSeconds - Darts[1].Value > 0.4f);
		}
	});
	TestTrue(FString::Printf(TEXT("Takes open the eyes first (%d)"), TakesWithEyes), TakesWithEyes > 0);
	return true;
}

// Not only in the intro: the awake dragon, the fighting dragon and the dying one have the same eyes.
bool FBFIntroPupilsTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	FIntroScene Scene;
	if (!SetUp(*this, Scene))
	{
		return false;
	}
	Scene.Intro->EndForGood();
	Scene.Tick();
	Scene.MovePlayer(NearDistance);
	Scene.TickWhile([&Scene]() { return !Scene.IsIn(Phase1); });
	if (!TestTrue(TEXT("The dragon fights without an intro"), Scene.IsIn(Phase1) && Scene.EyesAreTheClips()))
	{
		return false;
	}
	const USkeletalMeshComponent* Mesh = Scene.Dragon->GetMesh();
	for (const FEye& Eye : { RightEye, LeftEye })
	{
		const float Lean = PupilLean(Scene, Eye, FromTheFront, false);
		TestTrue(FString::Printf(TEXT("%s: the pupil stands upright on the head (leans %.1f degrees)"), Eye.Bone, Lean), Lean < MaxPupilLean);
		AddInfo(FString::Printf(TEXT("%s leans %.1f degrees"), Eye.Bone, Lean));
	}

	// From here on the head may lie any way, so the eyeball is held against its own place. A clip turns it by no more than 36 degrees.
	const auto EyeInHead = [Mesh](const FEye& Eye) { return Mesh->GetSocketTransform(Eye.Bone, RTS_ParentBoneSpace).GetRotation(); };
	const FQuat Upright[] = { EyeInHead(RightEye), EyeInHead(LeftEye) };
	float LargestTurn = 0.f;
	const auto Watch = [&]()
	{
		LargestTurn = FMath::Max3(LargestTurn, static_cast<float>(FMath::RadiansToDegrees(EyeInHead(RightEye).AngularDistance(Upright[0]))),
			static_cast<float>(FMath::RadiansToDegrees(EyeInHead(LeftEye).AngularDistance(Upright[1]))));
		return true;
	};
	Scene.TickWhile(Watch, 8.f);
	TestTrue(FString::Printf(TEXT("The pupils stay as they are in the fight (%.1f degrees)"), LargestTurn), LargestTurn < 40.f);
	LargestTurn = 0.f;
	SetHP(*Scene.DragonASC, 0.f);
	Scene.TickWhile(Watch, 8.f);
	TestTrue(TEXT("The dragon is dead"), Scene.DragonHas(BFGameplayTags::State_Dead));
	TestTrue(FString::Printf(TEXT("The pupils stay as they are in the death (%.1f degrees)"), LargestTurn), LargestTurn < 40.f);
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

// The cameras' keys are baked from the clip at the take's speed, so the montage has to be where the take's time puts it.
bool FBFIntroPaceTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	ForEachTake(*this, [this](FIntroScene& Scene, const FBFBossIntroTake& Take, const FString& Case)
	{
		if (Take.SkipsInAwaken())
		{
			return;
		}
		const FTakeTimes Times(Take);
		float Largest = 0.f;
		float End = 0.f;
		int32 TimedFrames = 0;
		float LargestAsleep = 0.f;
		Scene.TickWhile([&]()
		{
			const float ToWake = Times.Wake - Scene.Intro->GetCamera()->GetSeconds();
			if (Times.bHasEyes && Scene.SleepSecondsLeft() >= 0.f && ToWake < Times.Wake - Times.EyeCut - TickSeconds)
			{
				++TimedFrames;
				LargestAsleep = FMath::Max(LargestAsleep, FMath::Abs(Scene.SleepSecondsLeft() - ToWake));
			}
			if (Scene.AwakenSeconds() >= 0.f && Scene.Intro->GetPhase() != EBFIntroPhase::Black)
			{
				const float Expected = BFIntroRules::AwakenSeconds(Scene.Intro->GetCamera()->GetSeconds() - Times.Wake, Times.FullSpeed - Times.Wake, Take.AwakenPlayRate);
				End = Scene.AwakenSeconds();
				Largest = FMath::Max(Largest, FMath::Abs(End - Expected));
			}
			return Scene.Intro->GetPhase() != EBFIntroPhase::Black;
		});
		AddInfo(FString::Printf(TEXT("%s: the awakening is at %.2f s as the screen is black, at most %.4f s off the take"), *Case, End, Largest));
		TestTrue(FString::Printf(TEXT("%s: the awakening stays with the take (%.4f s off)"), *Case, Largest), Largest <= 0.5f * TickSeconds);
		if (Times.bHasEyes)
		{
			// The awakening starts from the sleep's last pose.
			TestTrue(FString::Printf(TEXT("%s: the sleep ends as the dragon wakes (%.4f s off in %d frames)"), *Case, LargestAsleep, TimedFrames), TimedFrames > 0 && LargestAsleep <= TickSeconds);
			TestTrue(FString::Printf(TEXT("%s: it ends in the roar on the hind legs (%.2f s)"), *Case, End), End > 6.5f && End < 9.3f);
		}
	});
	return true;
}

bool FBFIntroRoarTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	const FBFBossIntroTake& Take = *LoadIntro()->GetActiveTake();
	const FTakeTimes Times(Take);
	if (!TestEqual(TEXT("The active take has the wave and the dust"), Take.Cues.Num(), 2))
	{
		return false;
	}
	const float Burst = Times.FullSpeed + 1.1f;
	const float WaveSeconds = Take.Cues[0].Seconds;
	const float DustSeconds = Take.Cues[1].Seconds;
	TestEqual(TEXT("The wave starts with the burst"), WaveSeconds, Burst, 0.001f);
	TestTrue(FString::Printf(TEXT("The dust follows (%.2f s)"), DustSeconds), DustSeconds > Burst && DustSeconds < Burst + 0.5f);

	// Of two shakes on one row only one plays.
	TArray<int32> Rows;
	TArray<const UClass*> Shakes;
	for (const FMovieSceneBinding& Binding : static_cast<const UMovieScene*>(Take.Sequence->GetMovieScene())->GetBindings())
	{
		for (const UMovieSceneTrack* Track : Binding.GetTracks())
		{
			if (Track->IsA<UMovieSceneCameraShakeTrack>())
			{
				for (const UMovieSceneSection* Section : Track->GetAllSections())
				{
					Rows.AddUnique(Section->GetRowIndex());
					const UClass* Shake = CastChecked<UMovieSceneCameraShakeSection>(Section)->ShakeData.ShakeClass;
					TestNotNull(TEXT("A shake of the take has its asset"), Shake);
					Shakes.AddUnique(Shake);
				}
			}
		}
	}
	TestEqual(TEXT("The burst's shake and its tail have a row each"), Rows.Num(), 2);
	TestEqual(TEXT("The burst's shake and its tail are two shakes"), Shakes.Num(), 2);

	FIntroScene Scene;
	if (!SetUp(*this, Scene) || !RunTo(*this, Scene, { TEXT("The take"), EBFIntroPhase::Playing, 0.f }))
	{
		return false;
	}
	float WaveAt = 0.f;
	float DustAt = 0.f;
	float ShakeBefore = 0.f;
	float ShakeAtBurst = 0.f;
	float ShakeAfter = 0.f;
	int32 PlayerShakeFrames = 0;
	Scene.TickWhile([&]()
	{
		const float Seconds = Scene.Intro->GetCamera()->GetSeconds();
		const FString Cues = RoarCues(Scene);
		WaveAt = WaveAt == 0.f && Cues.Contains(TEXT("Wave")) ? Seconds : WaveAt;
		DustAt = DustAt == 0.f && Cues.Contains(TEXT("Dust")) ? Seconds : DustAt;
		float& Shake = Seconds < Burst - TickSeconds ? ShakeBefore : Seconds < Burst + 0.3f ? ShakeAtBurst : ShakeAfter;
		Shake = FMath::Max(Shake, TakeShake(Scene));
		PlayerShakeFrames += PlayerShakes(Scene) > 0 ? 1 : 0;
		return Scene.Intro->GetPhase() == EBFIntroPhase::Playing;
	});
	AddInfo(FString::Printf(TEXT("wave at %.3f s, dust at %.3f s, shake %.3f before, %.3f at the burst and %.3f degrees after it"), WaveAt, DustAt, ShakeBefore, ShakeAtBurst, ShakeAfter));
	TestEqual(TEXT("The wave's cue is on, in seconds of the take"), WaveAt, WaveSeconds, TimeTolerance);
	TestEqual(TEXT("The dust's cue is on, in seconds of the take"), DustAt, DustSeconds, TimeTolerance);
	TestTrue(FString::Printf(TEXT("Nothing shakes before the burst (%.4f degrees)"), ShakeBefore), ShakeBefore < 0.01f);
	// The noise starts at another place each time, so its size is not the same twice.
	TestTrue(FString::Printf(TEXT("The burst shakes the take's camera (%.2f degrees)"), ShakeAtBurst), ShakeAtBurst > 0.1f);
	TestTrue(FString::Printf(TEXT("The shake goes on after the burst (%.2f degrees)"), ShakeAfter), ShakeAfter > 0.05f);
	TestEqual(TEXT("The player's camera never shakes, in frames"), PlayerShakeFrames, 0);
	Scene.TickTo(EBFIntroPhase::FadingIn);
	ExpectNothingOfTheRoar(*this, Scene, TEXT("The fight lights up"));
	Scene.Tree->StopLogic(TEXT("Test end"));
	return true;
}

// The assets of build_dragon_intro.py.
bool FBFIntroTakesTest::RunTest(const FString& Parameters)
{
	using namespace BFIntroFlowTestData;

	const UBFBossIntroSettings* Settings = LoadIntro();
	if (!TestNotNull(TEXT("DA_Dragon_Combat has an intro"), Settings) || !TestEqual(TEXT("Takes: A to D"), Settings->Takes.Num(), 4))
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
		TestTrue(FString::Printf(TEXT("%s gives the control back within %.1f s (%.2f)"), *Case, MaxSecondsToControl, Total), Total <= MaxSecondsToControl);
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

		const FTakeTimes Times(Take);
		if (Times.bHasEyes && TestEqual(Case + TEXT(": the sleep, the shut face, the eye, the rising and the roar"), Cuts.Num(), 5))
		{
			const auto Start = [MovieScene, &Playback](const TRange<FFrameNumber>& Cut)
			{
				return static_cast<float>(MovieScene->GetTickResolution().AsSeconds(Cut.GetLowerBoundValue() - Playback.GetLowerBoundValue()));
			};
			// Take A of Q-008, which went by too fast.
			const float Before[] = { 1.6f, 1.4f, 1.6f, 3.8f, 2.6f };
			for (int32 Index = 0; Index < Cuts.Num(); ++Index)
			{
				const float Seconds = static_cast<float>(MovieScene->GetTickResolution().AsSeconds(Cuts[Index].Size<FFrameNumber>()));
				TestTrue(FString::Printf(TEXT("%s: cut %d is longer than before (%.2f s, %.2f before)"), *Case, Index + 1, Seconds, Before[Index]), Seconds > Before[Index] + 0.01f);
			}
			TestEqual(Case + TEXT(": the eye cut begins at its mark"), Start(Cuts[2]), Times.EyeCut, 0.001f);
			TestEqual(Case + TEXT(": a cut hides the change of speed"), Start(Cuts[4]), Times.FullSpeed, 0.001f);
			TestTrue(Case + TEXT(": the eyes open and the dragon wakes in the eye cut"), Times.EyeCut < Times.EyesOpen && Times.EyesOpen < Times.Wake && Times.Wake < Start(Cuts[3]));
		}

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
