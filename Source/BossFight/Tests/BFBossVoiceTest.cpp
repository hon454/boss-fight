#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFAnimNotify_GameplayCue.h"
#include "AbilitySystem/BFAnimNotifyState_HitWindow.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFAnimNotify_BossProjectile.h"
#include "Boss/BFAnimNotifyState_BossProjectile.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossVoiceComponent.h"
#include "Boss/BFBossVoiceRules.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameplayCueManager.h"
#include "Sound/SoundBase.h"
#include "Tests/BFTestBossAttacks.h"
#include "Tests/BFTestCues.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossVoiceOrderTest, "BossFight.Boss.Voice.Rules.TheStrongerVoiceStopsTheWeaker",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossVoiceGapTest, "BossFight.Boss.Voice.Rules.IdleVoicesKeepTheirGap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossVoiceStopTest, "BossFight.Boss.Voice.Rules.AnIdleVoiceStopsWithTheCalm",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonVoiceAttackTest, "BossFight.Dragon.Voice.AttacksHaveTheirVoices",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonVoiceTurnTest, "BossFight.Dragon.Voice.OneAtATime",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonVoiceIdleTest, "BossFight.Dragon.Voice.IdleOnlyBetweenAttacks",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFBossVoiceTestData
{
	constexpr float TickSeconds = 1.f / 60.f;
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_LeftClawSwipe.DA_Dragon_Attack_LeftClawSwipe");
	const TCHAR* const DeathPath = TEXT("/Game/_BossFight/Dragon/Montages/AM_Dragon_Death.AM_Dragon_Death");
	const TCHAR* const SleepPath = TEXT("/Game/_BossFight/Dragon/Montages/AM_Dragon_Stand.AM_Dragon_Stand");
	const TCHAR* const AwakeningPath = TEXT("/Game/_BossFight/Dragon/Montages/AM_Dragon_Equip.AM_Dragon_Equip");

	UBFBossVoiceSettings* MakeSettings()
	{
		UBFBossVoiceSettings* Settings = NewObject<UBFBossVoiceSettings>();
		Settings->IdleGapSeconds = FFloatInterval(4.f, 8.f);
		Settings->SettleSeconds = 0.5f;
		for (const float Weight : { 1.f, 1.f, 0.2f, 0.f })
		{
			FBFBossIdleVoice& Voice = Settings->IdleVoices.AddDefaulted_GetRef();
			Voice.Seconds = 2.f;
			Voice.Weight = Weight;
		}
		return Settings;
	}

	struct FSpan
	{
		FGameplayTag Tag;
		FFloatInterval Seconds;
	};

	// The cues under the tag that the montage holds, in the order they start.
	TArray<FSpan> FindCues(const UAnimMontage& Montage, const TCHAR* Parent)
	{
		TArray<FSpan> Spans;
		for (const FAnimNotifyEvent& Notify : Montage.Notifies)
		{
			const UBFAnimNotifyState_GameplayCue* Cue = Cast<UBFAnimNotifyState_GameplayCue>(Notify.NotifyStateClass);
			if (Cue && Cue->CueTag.ToString().StartsWith(Parent))
			{
				Spans.Add({ Cue->CueTag, FFloatInterval(Notify.GetTriggerTime(), Notify.GetEndTriggerTime()) });
			}
		}
		Spans.Sort([](const FSpan& A, const FSpan& B) { return A.Seconds.Min < B.Seconds.Min; });
		return Spans;
	}

	struct FVoiceScene
	{
		FBFTestWorld World;
		ABFBossCharacter* Dragon = nullptr;
		ABFTrainingDummy* Player = nullptr;
		UBFBossVoiceComponent* Voice = nullptr;

		bool Spawn(FAutomationTestBase& Test)
		{
			UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
			if (!Test.TestNotNull(TEXT("The dragon loads"), DragonClass))
			{
				return false;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Player = World.Get()->SpawnActor<ABFTrainingDummy>(ABFTrainingDummy::StaticClass(), FTransform(FVector(2500.0, 0.0, 0.0)), Params);
			Params.CustomPreSpawnInitialization = [](AActor* Actor)
			{
				ABFBossCharacter* Boss = CastChecked<ABFBossCharacter>(Actor);
				Boss->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
				Boss->bStartAIOnBeginPlay = false;
			};
			Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
			if (!Test.TestNotNull(TEXT("The player spawns"), Player) || !Test.TestNotNull(TEXT("The dragon spawns"), Dragon))
			{
				return false;
			}
			Player->GetCharacterMovement()->GravityScale = 0.f;
			Player->SetActorEnableCollision(false);
			World.Spawn<APlayerController>()->Possess(Player);
			Voice = Dragon->FindComponentByClass<UBFBossVoiceComponent>();
			return Test.TestNotNull(TEXT("The dragon has a voice"), Voice) && Test.TestTrue(TEXT("The dragon stands on a floor"), World.StandOnFloor(*Dragon));
		}

		void Tick(float Seconds)
		{
			for (float Time = 0.f; Time < Seconds; Time += TickSeconds)
			{
				++GFrameCounter;
				World.Get()->Tick(LEVELTICK_All, TickSeconds);
			}
		}

		// Ticks until the dragon has an idle voice. False if it has none in this time.
		bool WaitForIdleVoice(float Seconds)
		{
			for (float Time = 0.f; Time < Seconds; Time += TickSeconds)
			{
				Tick(TickSeconds);
				if (Voice->GetIdleCue().IsValid())
				{
					return true;
				}
			}
			return false;
		}

		void Add(const FGameplayTag& Tag, float SecondsSinceStart = 0.f)
		{
			FGameplayCueParameters Parameters;
			Parameters.TargetAttachComponent = Dragon->GetMesh();
			Parameters.RawMagnitude = SecondsSinceStart;
			UGameplayCueManager::AddGameplayCue_NonReplicated(Dragon, Tag, Parameters);
		}

		void Remove(const FGameplayTag& Tag) { UGameplayCueManager::RemoveGameplayCue_NonReplicated(Dragon, Tag, FGameplayCueParameters()); }
	};
}

bool FBFBossVoiceOrderTest::RunTest(const FString& Parameters)
{
	// From the weakest to the strongest (spec Q-094 AC2).
	const EBFBossVoice Order[] = { EBFBossVoice::Idle, EBFBossVoice::Windup, EBFBossVoice::Strike, EBFBossVoice::Shout, EBFBossVoice::Roar, EBFBossVoice::Death };
	for (int32 Starting = 0; Starting < UE_ARRAY_COUNT(Order); ++Starting)
	{
		for (int32 Sounding = 0; Sounding < UE_ARRAY_COUNT(Order); ++Sounding)
		{
			TestEqual(FString::Printf(TEXT("%s takes the turn of %s"), *UEnum::GetValueAsString(Order[Starting]), *UEnum::GetValueAsString(Order[Sounding])),
				BFBossVoiceRules::Interrupts(Order[Starting], Order[Sounding]), Starting >= Sounding);
		}
	}
	return true;
}

bool FBFBossVoiceGapTest::RunTest(const FString& Parameters)
{
	using namespace BFBossVoiceTestData;

	const UBFBossVoiceSettings* Settings = MakeSettings();
	FRandomStream Random(94);
	FBFBossIdleVoiceState State = BFBossVoiceRules::Begin(*Settings, Random);
	TArray<int32> Counts;
	Counts.Init(0, Settings->IdleVoices.Num());
	FFloatInterval Gaps(TNumericLimits<float>::Max(), 0.f);
	int32 Last = INDEX_NONE;
	double Silent = 0.0;
	double Sounded = 0.0;
	for (double Time = 0.0; Time < 6000.0; Time += TickSeconds)
	{
		const EBFBossIdleVoiceChange Change = BFBossVoiceRules::Advance(State, *Settings, true, TickSeconds, Random);
		(State.Sounding == INDEX_NONE ? Silent : Sounded) += TickSeconds;
		if (Change == EBFBossIdleVoiceChange::Start)
		{
			Gaps.Include(static_cast<float>(Silent));
			Sounded = 0.0;
			TestNotEqual(TEXT("The voice after the last one"), State.Sounding, Last);
			Last = State.Sounding;
			++Counts[Last];
		}
		else if (Change == EBFBossIdleVoiceChange::Stop)
		{
			TestEqual(TEXT("How long a voice sounds"), static_cast<float>(Sounded), 2.f, 2.f * TickSeconds);
			Silent = 0.0;
		}
	}
	TestTrue(FString::Printf(TEXT("The shortest gap, %.2f s, is 4 s"), Gaps.Min), Gaps.Min > 3.9f && Gaps.Min < 4.2f);
	TestTrue(FString::Printf(TEXT("The longest gap, %.2f s, is 8 s"), Gaps.Max), Gaps.Max > 7.8f && Gaps.Max < 8.1f);
	TestTrue(TEXT("The rare voice is heard, but less than half as often"), Counts[2] > 0 && Counts[2] * 2 < FMath::Min(Counts[0], Counts[1]));
	TestEqual(TEXT("A voice without weight is never heard"), Counts[3], 0);
	return true;
}

bool FBFBossVoiceStopTest::RunTest(const FString& Parameters)
{
	using namespace BFBossVoiceTestData;

	const UBFBossVoiceSettings* Settings = MakeSettings();
	FRandomStream Random(94);
	FBFBossIdleVoiceState State;
	TestEqual(TEXT("A free boss settles first"), BFBossVoiceRules::Advance(State, *Settings, true, 0.4f, Random), EBFBossIdleVoiceChange::None);
	TestEqual(TEXT("Then it may speak"), BFBossVoiceRules::Advance(State, *Settings, true, 0.2f, Random), EBFBossIdleVoiceChange::Start);
	const int32 First = State.Sounding;
	TestEqual(TEXT("An attack stops the voice"), BFBossVoiceRules::Advance(State, *Settings, false, 0.1f, Random), EBFBossIdleVoiceChange::Stop);
	TestEqual(TEXT("It counts as the last one"), State.Last, First);
	// Longer than the longest gap.
	for (int32 Step = 0; Step < 100; ++Step)
	{
		TestEqual(TEXT("Nothing starts in an attack"), BFBossVoiceRules::Advance(State, *Settings, false, 0.1f, Random), EBFBossIdleVoiceChange::None);
	}
	TestEqual(TEXT("After the attack it settles again"), BFBossVoiceRules::Advance(State, *Settings, true, 0.4f, Random), EBFBossIdleVoiceChange::None);
	TestEqual(TEXT("The time in the attack counts for the gap"), BFBossVoiceRules::Advance(State, *Settings, true, 0.2f, Random), EBFBossIdleVoiceChange::Start);
	return true;
}

bool FBFDragonVoiceAttackTest::RunTest(const FString& Parameters)
{
	using namespace BFBossVoiceTestData;

	const FName Rush = TEXT("DA_Dragon_Attack_RushCombo");
	const FName Dive = TEXT("DA_Dragon_Attack_DiveSlam");
	// The attacks of the fire and the roar have voices of their own (spec Q-097).
	const TMap<FName, TArray<FGameplayTag>> FireAndRoar = {
		{ TEXT("DA_Dragon_Attack_Roar"), { BFGameplayTags::GameplayCue_Dragon_Voice_Roar_Battle } },
		{ TEXT("DA_Dragon_Attack_RearingFireballs"), { BFGameplayTags::GameplayCue_Dragon_Voice_Roar_Rearing, BFGameplayTags::GameplayCue_Dragon_Voice_Fireball,
			BFGameplayTags::GameplayCue_Dragon_Voice_Fireball, BFGameplayTags::GameplayCue_Dragon_Voice_Fireball } },
		{ TEXT("DA_Dragon_Attack_LineBreath"), { BFGameplayTags::GameplayCue_Dragon_Voice_Brace, BFGameplayTags::GameplayCue_Dragon_Voice_Breath, BFGameplayTags::GameplayCue_Dragon_Voice_Roar_AfterBreath } },
		{ TEXT("DA_Dragon_Attack_FlameSweep"), { BFGameplayTags::GameplayCue_Dragon_Voice_Roar_BeforeSweep, BFGameplayTags::GameplayCue_Dragon_Voice_Breath } },
		{ TEXT("DA_Dragon_Attack_BackJumpBreath"), { BFGameplayTags::GameplayCue_Dragon_Voice_Breath } },
	};
	int32 FireAndRoarFound = 0;
	// A voice waits for the idle voice to die away before it starts.
	constexpr float Start = 0.2f;
	int32 Strikes = 0;
	int32 Shouts = 0;
	const auto CheckVoices = [this](const FString& Name, const TArray<FSpan>& Voices)
	{
		for (int32 Index = 0; Index < Voices.Num(); ++Index)
		{
			TestFalse(FString::Printf(TEXT("%s: %s has a sound"), *Name, *Voices[Index].Tag.ToString()), BFTestCues::ReadSounds(Voices[Index].Tag).IsEmpty());
			TestTrue(FString::Printf(TEXT("%s: %s dies away and is not cut"), *Name, *Voices[Index].Tag.ToString()), BFTestCues::ReadLoopingFadeOutSeconds(Voices[Index].Tag) > 0.f);
			if (Index > 0)
			{
				const float Fade = BFTestCues::ReadLoopingFadeOutSeconds(Voices[Index - 1].Tag);
				TestTrue(FString::Printf(TEXT("%s: %s starts after the voice before has died away"), *Name, *Voices[Index].Tag.ToString()), Voices[Index].Seconds.Min >= Voices[Index - 1].Seconds.Max + Fade);
			}
		}
	};
	// The cue stays on until the wave is over. The user heard a roar and a breath that stop before that as cut off (spec Q-097).
	const auto CheckDiesAwayByItself = [this](const FString& Name, const TArray<FSpan>& Voices, const FGameplayTag& Tag)
	{
		const FString Label = Name + TEXT(": ") + Tag.ToString();
		const FSpan* Voice = Voices.FindByPredicate([&Tag](const FSpan& Each) { return Each.Tag == Tag; });
		const float WaveSeconds = BFTestCues::ReadWaveSeconds(Tag);
		if (TestTrue(Label + TEXT(" has a place and a wave"), Voice && WaveSeconds > 0.f))
		{
			const float Seconds = Voice->Seconds.Max - Voice->Seconds.Min;
			TestTrue(FString::Printf(TEXT("%s dies away by itself (on for %.2f s, the wave is %.2f s)"), *Label, Seconds, WaveSeconds), Seconds >= WaveSeconds);
		}
	};
	for (const UBFBossAttackDefinition* Attack : BFTestBossAttacks::LoadDragonAttacks(*this))
	{
		const FString Name = Attack->GetName();
		const TArray<FSpan> Voices = FindCues(*Attack->Montage, TEXT("GameplayCue.Dragon.Voice."));
		TArray<FFloatInterval> Windows;
		for (const FAnimNotifyEvent& Notify : Attack->Montage->Notifies)
		{
			if (Cast<UBFAnimNotifyState_HitWindow>(Notify.NotifyStateClass))
			{
				Windows.Emplace(Notify.GetTriggerTime(), Notify.GetEndTriggerTime());
			}
		}
		Windows.Sort([](const FFloatInterval& A, const FFloatInterval& B) { return A.Min < B.Min; });
		if (const TArray<FGameplayTag>* Own = FireAndRoar.Find(Attack->GetFName()))
		{
			++FireAndRoarFound;
			TArray<FGameplayTag> Held;
			Algo::Transform(Voices, Held, &FSpan::Tag);
			TestTrue(FString::Printf(TEXT("%s has its %d voices in their order, held %d"), *Name, Own->Num(), Held.Num()), Held == *Own);
			CheckVoices(Name, Voices);
			if (Own->Contains(BFGameplayTags::GameplayCue_Dragon_Voice_Roar_BeforeSweep))
			{
				CheckDiesAwayByItself(Name, Voices, BFGameplayTags::GameplayCue_Dragon_Voice_Roar_BeforeSweep);
			}
			for (const FAnimNotifyEvent& Notify : Attack->Montage->Notifies)
			{
				const float Seconds = Notify.GetTriggerTime();
				if (Cast<UBFAnimNotifyState_BossProjectile>(Notify.NotifyStateClass))
				{
					TestTrue(FString::Printf(TEXT("%s: the flame at %.2f s starts with a voice"), *Name, Seconds), Voices.ContainsByPredicate([Seconds](const FSpan& Voice)
					{
						return Voice.Tag == BFGameplayTags::GameplayCue_Dragon_Voice_Breath && FMath::IsNearlyEqual(Voice.Seconds.Min, Seconds, 0.05f);
					}));
				}
				else if (Cast<UBFAnimNotify_BossProjectile>(Notify.Notify))
				{
					TestTrue(FString::Printf(TEXT("%s: the shot at %.2f s has a voice"), *Name, Seconds), Voices.ContainsByPredicate([Seconds](const FSpan& Voice)
					{
						return Voice.Tag == BFGameplayTags::GameplayCue_Dragon_Voice_Fireball && Voice.Seconds.Min <= Seconds && Voice.Seconds.Max >= Seconds;
					}));
				}
			}
			continue;
		}
		if (!TestFalse(Name + TEXT(" strikes with the body, or the test knows its voices"), Windows.IsEmpty()))
		{
			continue;
		}

		TArray<FGameplayTag> Expected = { BFGameplayTags::GameplayCue_Dragon_Voice_Windup };
		if (Attack->GetFName() == Rush || Attack->GetFName() == Dive)
		{
			Expected.Add(Attack->GetFName() == Rush ? BFGameplayTags::GameplayCue_Dragon_Voice_Rush : BFGameplayTags::GameplayCue_Dragon_Voice_Dive);
			++Shouts;
		}
		const TArray<FSpan> Swings = FindCues(*Attack->Montage, TEXT("GameplayCue.Dragon.Swing."));
		const FFloatInterval LastWindow = Windows.Last();
		const bool bStrikes = Swings.ContainsByPredicate([&LastWindow](const FSpan& Swing) { return Swing.Seconds.Min <= LastWindow.Max && Swing.Seconds.Max >= LastWindow.Min; });
		if (bStrikes)
		{
			Expected.Add(BFGameplayTags::GameplayCue_Dragon_Voice_Strike);
			++Strikes;
		}
		TArray<FGameplayTag> Held;
		Algo::Transform(Voices, Held, &FSpan::Tag);
		if (!TestTrue(FString::Printf(TEXT("%s has %d voices in their order, held %d"), *Name, Expected.Num(), Held.Num()), Held == Expected))
		{
			continue;
		}
		CheckVoices(Name, Voices);
		TestTrue(Name + TEXT(": the snarl starts with the attack"), Voices[0].Seconds.Min <= Start);
		if (bStrikes)
		{
			TestTrue(Name + TEXT(": the bark falls on the last strike"), Voices.Last().Seconds.Min <= LastWindow.Max && Voices.Last().Seconds.Max >= LastWindow.Max && Voices.Last().Seconds.Min > LastWindow.Min - 0.35f);
		}
	}
	TestTrue(TEXT("Some attacks bark"), Strikes > 0);
	TestEqual(TEXT("The attacks that shout"), Shouts, 2);
	TestEqual(TEXT("The attacks of the fire and the roar"), FireAndRoarFound, FireAndRoar.Num());

	const UAnimMontage* Death = LoadObject<UAnimMontage>(nullptr, DeathPath);
	if (TestNotNull(TEXT("The death loads"), Death))
	{
		const TArray<FSpan> Voices = FindCues(*Death, TEXT("GameplayCue.Dragon.Voice."));
		CheckVoices(TEXT("The death"), Voices);
		TestTrue(TEXT("The dragon screams once as it starts to die"), Voices.Num() == 1 && Voices[0].Tag == BFGameplayTags::GameplayCue_Dragon_Voice_Death && Voices[0].Seconds.Min <= Start);
	}
	const TPair<const TCHAR*, TArray<FGameplayTag>> Intro[] = {
		{ SleepPath, TArray<FGameplayTag>{ BFGameplayTags::GameplayCue_Dragon_Voice_Sleep_Inhale, BFGameplayTags::GameplayCue_Dragon_Voice_Sleep_Exhale } },
		{ AwakeningPath, TArray<FGameplayTag>{ BFGameplayTags::GameplayCue_Dragon_Voice_Idle_RollingGrowl, BFGameplayTags::GameplayCue_Dragon_Voice_Roar_Awaken } },
	};
	for (const TPair<const TCHAR*, TArray<FGameplayTag>>& Part : Intro)
	{
		const UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, Part.Key);
		if (TestNotNull(Part.Key, Montage))
		{
			const TArray<FSpan> Voices = FindCues(*Montage, TEXT("GameplayCue.Dragon.Voice."));
			TArray<FGameplayTag> Held;
			Algo::Transform(Voices, Held, &FSpan::Tag);
			TestTrue(FString::Printf(TEXT("%s has its voices, held %d"), Part.Key, Held.Num()), Held == Part.Value);
			CheckVoices(Montage->GetName(), Voices);
			if (Part.Key == SleepPath)
			{
				CheckDiesAwayByItself(Montage->GetName(), Voices, BFGameplayTags::GameplayCue_Dragon_Voice_Sleep_Inhale);
				CheckDiesAwayByItself(Montage->GetName(), Voices, BFGameplayTags::GameplayCue_Dragon_Voice_Sleep_Exhale);
			}
		}
	}
	return true;
}

bool FBFDragonVoiceTurnTest::RunTest(const FString& Parameters)
{
	using namespace BFBossVoiceTestData;

	FVoiceScene Scene;
	if (!Scene.Spawn(*this))
	{
		return false;
	}
	TestFalse(TEXT("A dragon that has not noticed the player is quiet"), Scene.Voice->GetVoice().IsSet());

	const TPair<FGameplayTag, EBFBossVoice> Voices[] = { { BFGameplayTags::GameplayCue_Dragon_Voice_Idle_Growl, EBFBossVoice::Idle }, { BFGameplayTags::GameplayCue_Dragon_Voice_Idle_Exhale, EBFBossVoice::Idle },
		{ BFGameplayTags::GameplayCue_Dragon_Voice_Idle_ThroatGrowl, EBFBossVoice::Idle }, { BFGameplayTags::GameplayCue_Dragon_Voice_Idle_RollingGrowl, EBFBossVoice::Idle },
		{ BFGameplayTags::GameplayCue_Dragon_Voice_Idle_ThroatRumble, EBFBossVoice::Idle }, { BFGameplayTags::GameplayCue_Dragon_Voice_Sleep_Inhale, EBFBossVoice::Idle },
		{ BFGameplayTags::GameplayCue_Dragon_Voice_Sleep_Exhale, EBFBossVoice::Idle }, { BFGameplayTags::GameplayCue_Dragon_Voice_Brace, EBFBossVoice::Windup }, { BFGameplayTags::GameplayCue_Dragon_Voice_Windup, EBFBossVoice::Windup },
		{ BFGameplayTags::GameplayCue_Dragon_Voice_Strike, EBFBossVoice::Strike }, { BFGameplayTags::GameplayCue_Dragon_Voice_Rush, EBFBossVoice::Shout },
		{ BFGameplayTags::GameplayCue_Dragon_Voice_Dive, EBFBossVoice::Shout }, { BFGameplayTags::GameplayCue_Dragon_Voice_Breath, EBFBossVoice::Shout },
		{ BFGameplayTags::GameplayCue_Dragon_Voice_Fireball, EBFBossVoice::Strike }, { BFGameplayTags::GameplayCue_Dragon_Voice_Roar_Battle, EBFBossVoice::Roar },
		{ BFGameplayTags::GameplayCue_Dragon_Voice_Roar_Awaken, EBFBossVoice::Roar }, { BFGameplayTags::GameplayCue_Dragon_Voice_Roar_Rearing, EBFBossVoice::Roar },
		{ BFGameplayTags::GameplayCue_Dragon_Voice_Roar_AfterBreath, EBFBossVoice::Roar }, { BFGameplayTags::GameplayCue_Dragon_Voice_Roar_BeforeSweep, EBFBossVoice::Roar },
		{ BFGameplayTags::GameplayCue_Dragon_Voice_Death, EBFBossVoice::Death } };
	for (const TPair<FGameplayTag, EBFBossVoice>& Voice : Voices)
	{
		Scene.Add(Voice.Key);
		TestTrue(Voice.Key.ToString() + TEXT(" is heard with its strength"), Scene.Voice->GetVoice() == Voice.Value);
		Scene.Remove(Voice.Key);
		TestFalse(Voice.Key.ToString() + TEXT(" ends with its cue"), Scene.Voice->GetVoice().IsSet());
	}

	Scene.Add(BFGameplayTags::GameplayCue_Dragon_Voice_Rush);
	Scene.Add(BFGameplayTags::GameplayCue_Dragon_Voice_Strike);
	TestTrue(TEXT("A bark does not stop a shout"), Scene.Voice->GetVoice() == EBFBossVoice::Shout);
	Scene.Remove(BFGameplayTags::GameplayCue_Dragon_Voice_Strike);
	TestTrue(TEXT("The end of a refused voice changes nothing"), Scene.Voice->GetVoice() == EBFBossVoice::Shout);
	Scene.Add(BFGameplayTags::GameplayCue_Dragon_Voice_Death);
	TestTrue(TEXT("The scream stops a shout"), Scene.Voice->GetVoice() == EBFBossVoice::Death);
	Scene.Remove(BFGameplayTags::GameplayCue_Dragon_Voice_Rush);
	TestTrue(TEXT("The end of the stopped voice leaves the scream"), Scene.Voice->GetVoice() == EBFBossVoice::Death);
	Scene.Remove(BFGameplayTags::GameplayCue_Dragon_Voice_Death);
	TestFalse(TEXT("Then the dragon is quiet"), Scene.Voice->GetVoice().IsSet());

	// The intro places the sleep in the middle of a round.
	Scene.Add(BFGameplayTags::GameplayCue_Dragon_Voice_Sleep_Inhale, 1.f);
	TestFalse(TEXT("A breath that the chest has half drawn does not begin"), Scene.Voice->GetVoice().IsSet());
	Scene.Remove(BFGameplayTags::GameplayCue_Dragon_Voice_Sleep_Inhale);
	return true;
}

bool FBFDragonVoiceIdleTest::RunTest(const FString& Parameters)
{
	using namespace BFBossVoiceTestData;

	FVoiceScene Scene;
	if (!Scene.Spawn(*this))
	{
		return false;
	}
	const UBFBossCombatSettings* Combat = Scene.Dragon->GetCombat()->GetSettings();
	const UBFBossVoiceSettings* Settings = Combat ? Combat->Voice.Get() : nullptr;
	if (!TestNotNull(TEXT("The dragon has voice settings"), Settings))
	{
		return false;
	}
	const float LongEnough = Settings->IdleGapSeconds.Max + Settings->SettleSeconds + 1.f;

	TestFalse(TEXT("A dragon that has not noticed the player stays quiet"), Scene.WaitForIdleVoice(LongEnough));
	Scene.Dragon->GetCombat()->SetEngagedWithoutTree(true);
	TestTrue(TEXT("The dragon growls between attacks"), Scene.WaitForIdleVoice(LongEnough));
	TestTrue(TEXT("The growl has the turn"), Scene.Voice->GetVoice() == EBFBossVoice::Idle);

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestTrue(TEXT("The attack starts"), Scene.Dragon->GetCombat()->StartAttack(Scene.Player, Attack)))
	{
		return false;
	}
	Scene.Tick(3.f * TickSeconds);
	TestFalse(TEXT("The growl stops as an attack starts"), Scene.Voice->GetIdleCue().IsValid());
	Scene.Tick(0.3f);
	TestTrue(TEXT("The attack snarls"), Scene.Voice->GetVoice() == EBFBossVoice::Windup);
	Scene.Dragon->GetAbilitySystemComponent()->CancelAllAbilities();
	Scene.Tick(0.1f);
	TestFalse(TEXT("The snarl ends with the attack"), Scene.Voice->GetVoice().IsSet());

	// The head watches the player after the follow-through, but the attack still runs.
	bool bGrowls = false;
	for (float Time = 0.f; Time < LongEnough + Attack->Montage->GetPlayLength(); Time += TickSeconds)
	{
		if (!Scene.Dragon->GetCombat()->IsAttacking() && !TestTrue(TEXT("The next attack starts"), Scene.Dragon->GetCombat()->StartAttack(Scene.Player, Attack)))
		{
			break;
		}
		bGrowls |= Scene.WaitForIdleVoice(TickSeconds);
	}
	TestFalse(TEXT("Attacks that follow each other leave no growl"), bGrowls);
	Scene.Dragon->GetAbilitySystemComponent()->CancelAllAbilities();

	TestTrue(TEXT("The dragon growls again"), Scene.WaitForIdleVoice(LongEnough));
	UAbilitySystemComponent* PlayerASC = Scene.Player->GetAbilitySystemComponent();
	PlayerASC->AddLooseGameplayTag(BFGameplayTags::State_Dead);
	Scene.Tick(3.f * TickSeconds);
	TestFalse(TEXT("The growl stops as the player dies"), Scene.Voice->GetIdleCue().IsValid());
	TestFalse(TEXT("The dragon stays quiet over a dead player"), Scene.WaitForIdleVoice(LongEnough));
	PlayerASC->RemoveLooseGameplayTag(BFGameplayTags::State_Dead);
	Scene.Dragon->GetAbilitySystemComponent()->AddLooseGameplayTag(BFGameplayTags::State_Dead);
	TestFalse(TEXT("A dead dragon stays quiet"), Scene.WaitForIdleVoice(LongEnough));
	return true;
}

#endif
