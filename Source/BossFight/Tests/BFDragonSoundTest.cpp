#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFAnimNotify_GameplayCue.h"
#include "AbilitySystem/BFAnimNotifyState_HitWindow.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Algo/Count.h"
#include "Animation/AnimMontage.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Boss/BFAnimNotify_BossProjectile.h"
#include "Boss/BFAnimNotifyState_BossProjectile.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossProjectileDefinition.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Components/AudioComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Tests/BFTestCues.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonAttackSoundTest, "BossFight.Dragon.Sound.EveryAttackIsHeard",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonWingSoundTest, "BossFight.Dragon.Sound.WingsBeat",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonDeathFallSoundTest, "BossFight.Dragon.Sound.DeathFallRingsOut",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFireballFlightSoundTest, "BossFight.Dragon.Sound.FireballGrowsLouderInFlight",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBreathEndSoundTest, "BossFight.Dragon.Sound.BreathBreaksOff",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBreathCutSoundTest, "BossFight.Dragon.Sound.RetryEndsTheBreathInSilence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonSoundTestData
{
	constexpr float Tolerance = 0.05f;

	TArray<const UBFBossAttackDefinition*> LoadAttacks()
	{
		const FName DataPath = TEXT("/Game/_BossFight/Dragon/Data");
		FARFilter Filter;
		Filter.PackagePaths.Add(DataPath);
		Filter.ClassPaths.Add(UBFBossAttackDefinition::StaticClass()->GetClassPathName());
		TArray<FAssetData> Assets;
		IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		AssetRegistry.ScanPathsSynchronous({ DataPath.ToString() });
		AssetRegistry.GetAssets(Filter, Assets);
		TArray<const UBFBossAttackDefinition*> Attacks;
		for (const FAssetData& Asset : Assets)
		{
			Attacks.Add(CastChecked<UBFBossAttackDefinition>(Asset.GetAsset()));
		}
		return Attacks;
	}

	bool IsHeard(FAutomationTestBase& Test, const FGameplayTag& CueTag)
	{
		const TArray<const USoundBase*> Sounds = BFTestCues::ReadSounds(CueTag);
		for (const USoundBase* Sound : Sounds)
		{
			if (Test.TestNotNull(CueTag.ToString() + TEXT(": the sound loads"), Sound))
			{
				Test.TestNotNull(CueTag.ToString() + TEXT(": the sound comes from its place"), Sound->AttenuationSettings.Get());
			}
		}
		return !Sounds.IsEmpty();
	}

	// The spans of the montage's sounding cues in the order they start. A step, a jump, a beat of the wings or a voice is not the sound of a strike.
	// The roar is: it strikes with its voice.
	TArray<FFloatInterval> FindSounds(FAutomationTestBase& Test, const UAnimMontage& Montage)
	{
		TArray<FFloatInterval> Spans;
		for (const FAnimNotifyEvent& Notify : Montage.Notifies)
		{
			const UBFAnimNotify_GameplayCue* Once = Cast<UBFAnimNotify_GameplayCue>(Notify.Notify);
			const UBFAnimNotifyState_GameplayCue* Active = Cast<UBFAnimNotifyState_GameplayCue>(Notify.NotifyStateClass);
			const FGameplayTag Tag = Once ? Once->CueTag : Active ? Active->CueTag : FGameplayTag();
			const bool bBody = Tag == BFGameplayTags::GameplayCue_Dragon_Footfall_Heavy || Tag == BFGameplayTags::GameplayCue_Dragon_Footfall_Light || Tag == BFGameplayTags::GameplayCue_Dragon_TakeOff
				|| Tag == BFGameplayTags::GameplayCue_Dragon_RearUp || Tag == BFGameplayTags::GameplayCue_Dragon_Wing_Beat || Tag == BFGameplayTags::GameplayCue_Dragon_Wing_Open;
			const bool bVoice = Tag.ToString().StartsWith(TEXT("GameplayCue.Dragon.Voice.")) && !Tag.ToString().StartsWith(TEXT("GameplayCue.Dragon.Voice.Roar."));
			if (Tag.IsValid() && !bBody && !bVoice && IsHeard(Test, Tag))
			{
				Spans.Emplace(Notify.GetTriggerTime(), Active ? Notify.GetEndTriggerTime() : Notify.GetTriggerTime());
			}
		}
		Spans.Sort([](const FFloatInterval& A, const FFloatInterval& B) { return A.Min < B.Min; });
		return Spans;
	}

	const UAnimMontage* LoadMontage(FAutomationTestBase& Test, const TCHAR* Name)
	{
		const UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, *FString::Printf(TEXT("/Game/_BossFight/Dragon/Montages/%s.%s"), Name, Name));
		Test.TestNotNull(Name, Montage);
		return Montage;
	}

	TArray<FFloatInterval> FindActive(const UAnimMontage& Montage, const FGameplayTag& Tag)
	{
		TArray<FFloatInterval> Spans;
		for (const FAnimNotifyEvent& Notify : Montage.Notifies)
		{
			const UBFAnimNotifyState_GameplayCue* Cue = Cast<UBFAnimNotifyState_GameplayCue>(Notify.NotifyStateClass);
			if (Cue && Cue->CueTag == Tag)
			{
				Spans.Emplace(Notify.GetTriggerTime(), Notify.GetEndTriggerTime());
			}
		}
		Spans.Sort([](const FFloatInterval& A, const FFloatInterval& B) { return A.Min < B.Min; });
		return Spans;
	}

	// The times at which the montage executes the cue, in order.
	TArray<float> FindExecuted(const UAnimMontage& Montage, const FGameplayTag& Tag)
	{
		TArray<float> Times;
		for (const FAnimNotifyEvent& Notify : Montage.Notifies)
		{
			const UBFAnimNotify_GameplayCue* Cue = Cast<UBFAnimNotify_GameplayCue>(Notify.Notify);
			if (Cue && Cue->CueTag == Tag)
			{
				Times.Add(Notify.GetTriggerTime());
			}
		}
		Times.Sort();
		return Times;
	}
}

bool FBFDragonAttackSoundTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonSoundTestData;

	int32 Checked = 0;
	for (const UBFBossAttackDefinition* Attack : LoadAttacks())
	{
		const FString Name = Attack->GetName();
		if (!TestNotNull(Name + TEXT(" has a montage"), Attack->Montage.Get()))
		{
			continue;
		}
		TArray<FFloatInterval> Sounds = FindSounds(*this, *Attack->Montage);
		TArray<FFloatInterval> Windows;
		bool bShoots = false;
		for (const FAnimNotifyEvent& Notify : Attack->Montage->Notifies)
		{
			const FFloatInterval Span(Notify.GetTriggerTime(), Notify.GetEndTriggerTime());
			if (Cast<UBFAnimNotifyState_HitWindow>(Notify.NotifyStateClass))
			{
				Windows.Add(Span);
			}
			else if (Cast<UBFAnimNotifyState_BossProjectile>(Notify.NotifyStateClass))
			{
				bShoots = true;
				TestTrue(FString::Printf(TEXT("%s: the fire from %.2f to %.2f s is heard for as long as it pours"), *Name, Span.Min, Span.Max), Sounds.ContainsByPredicate([&Span](const FFloatInterval& Sound)
				{
					return FMath::IsNearlyEqual(Sound.Min, Span.Min, Tolerance) && FMath::IsNearlyEqual(Sound.Max, Span.Max, Tolerance);
				}));
			}
			else if (const UBFAnimNotify_BossProjectile* Shot = Cast<UBFAnimNotify_BossProjectile>(Notify.Notify))
			{
				bShoots = true;
				if (TestNotNull(Name + TEXT(": the shot has a projectile"), Shot->Projectile.Get()))
				{
					TestTrue(Name + TEXT(": the shot is heard"), IsHeard(*this, Shot->Projectile->LaunchCue));
					TestTrue(Name + TEXT(": the explosion is heard"), IsHeard(*this, Shot->Projectile->ExplosionCue));
				}
			}
		}
		TestTrue(Name + TEXT(" strikes or shoots"), bShoots || !Windows.IsEmpty());
		Windows.Sort([](const FFloatInterval& A, const FFloatInterval& B) { return A.Min < B.Min; });
		for (const FFloatInterval& Window : Windows)
		{
			// Every strike has a sound of its own.
			const int32 Own = Sounds.IndexOfByPredicate([&Window](const FFloatInterval& Sound) { return Sound.Min <= Window.Max && Sound.Max >= Window.Min; });
			if (TestTrue(FString::Printf(TEXT("%s: the strike from %.2f to %.2f s is heard"), *Name, Window.Min, Window.Max), Own != INDEX_NONE))
			{
				Sounds.RemoveAt(Own);
			}
		}
		++Checked;
	}
	TestTrue(TEXT("The dragon has attacks"), Checked > 0);

	const TPair<const TCHAR*, FGameplayTag> Bodies[] = { { TEXT("AM_Dragon_BackJumpBreath"), BFGameplayTags::GameplayCue_Dragon_TakeOff },
		{ TEXT("AM_Dragon_DiveSlam"), BFGameplayTags::GameplayCue_Dragon_TakeOff }, { TEXT("AM_Dragon_RearingFireballs"), BFGameplayTags::GameplayCue_Dragon_RearUp },
		{ TEXT("AM_Dragon_Equip"), BFGameplayTags::GameplayCue_Dragon_AwakenRearUp } };
	for (const TPair<const TCHAR*, FGameplayTag>& Body : Bodies)
	{
		const UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, *FString::Printf(TEXT("/Game/_BossFight/Dragon/Montages/%s.%s"), Body.Key, Body.Key));
		if (TestNotNull(Body.Key, Montage))
		{
			const int32 Held = Algo::CountIf(Montage->Notifies, [&Body](const FAnimNotifyEvent& Notify)
			{
				const UBFAnimNotifyState_GameplayCue* Cue = Cast<UBFAnimNotifyState_GameplayCue>(Notify.NotifyStateClass);
				return Cue && Cue->CueTag == Body.Value;
			});
			TestEqual(FString::Printf(TEXT("%s: the body leaves the floor once with a sound"), Body.Key), Held, 1);
			TestTrue(Body.Value.ToString() + TEXT(" is heard"), IsHeard(*this, Body.Value));
		}
	}
	// The montages whose steps nothing else watches: how many hard, light and waking ones each has.
	struct FSteps
	{
		const TCHAR* Montage;
		int32 Heavy;
		int32 Light;
		int32 Awaken;
	};
	for (const FSteps& Steps : { FSteps{ TEXT("AM_Dragon_Equip"), 2, 1, 5 }, FSteps{ TEXT("AM_Dragon_LineBreath"), 1, 1, 0 } })
	{
		const UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, *FString::Printf(TEXT("/Game/_BossFight/Dragon/Montages/%s.%s"), Steps.Montage, Steps.Montage));
		if (TestNotNull(Steps.Montage, Montage))
		{
			const auto Count = [Montage](const FGameplayTag& Tag)
			{
				return static_cast<int32>(Algo::CountIf(Montage->Notifies, [&Tag](const FAnimNotifyEvent& Notify)
				{
					const UBFAnimNotify_GameplayCue* Cue = Cast<UBFAnimNotify_GameplayCue>(Notify.Notify);
					return Cue && Cue->CueTag == Tag && !Cue->FloorBone.IsNone();
				}));
			};
			TestEqual(FString::Printf(TEXT("%s: the hard steps"), Steps.Montage), Count(BFGameplayTags::GameplayCue_Dragon_Footfall_Heavy), Steps.Heavy);
			TestEqual(FString::Printf(TEXT("%s: the light steps"), Steps.Montage), Count(BFGameplayTags::GameplayCue_Dragon_Footfall_Light), Steps.Light);
			TestEqual(FString::Printf(TEXT("%s: the steps of the waking dragon"), Steps.Montage), Count(BFGameplayTags::GameplayCue_Dragon_Footfall_Awaken), Steps.Awaken);
		}
	}
	for (const FGameplayTag& Tag : { FGameplayTag(BFGameplayTags::GameplayCue_Dragon_Footfall_Heavy), FGameplayTag(BFGameplayTags::GameplayCue_Dragon_Footfall_Light),
		FGameplayTag(BFGameplayTags::GameplayCue_Dragon_Footfall_Awaken), FGameplayTag(BFGameplayTags::GameplayCue_Dragon_RushCombo) })
	{
		TestTrue(Tag.ToString() + TEXT(" is heard"), IsHeard(*this, Tag));
	}
	return true;
}

bool FBFDragonWingSoundTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonSoundTestData;

	const FGameplayTag Beat = BFGameplayTags::GameplayCue_Dragon_Wing_Beat;
	const FGameplayTag Open = BFGameplayTags::GameplayCue_Dragon_Wing_Open;
	TestTrue(TEXT("A beat is heard"), IsHeard(*this, Beat));
	TestTrue(TEXT("The opening wings are heard"), IsHeard(*this, Open));

	struct FWings
	{
		const TCHAR* Montage;
		int32 Beats;
		int32 Opens;
	};
	// The sound of the jump holds the one beat of the back jump and the first one of the dive. The awakening has no sound of the wings.
	for (const FWings& Wings : { FWings{ TEXT("AM_Dragon_RearingFireballs"), 3, 1 }, FWings{ TEXT("AM_Dragon_DiveSlam"), 3, 0 }, FWings{ TEXT("AM_Dragon_BackJumpBreath"), 0, 0 },
		FWings{ TEXT("AM_Dragon_Equip"), 0, 0 } })
	{
		if (const UAnimMontage* Montage = LoadMontage(*this, Wings.Montage))
		{
			TestEqual(FString::Printf(TEXT("%s: the beats"), Wings.Montage), FindExecuted(*Montage, Beat).Num(), Wings.Beats);
			TestEqual(FString::Printf(TEXT("%s: the opening wings"), Wings.Montage), FindExecuted(*Montage, Open).Num(), Wings.Opens);
			TestEqual(FString::Printf(TEXT("%s: no beat is held on, which would cut it at the end of a section"), Wings.Montage), FindActive(*Montage, Beat).Num() + FindActive(*Montage, Open).Num(), 0);
		}
	}

	// Half of the dives leave the section Loop out. It is one beat long, so they have one beat less.
	if (const UAnimMontage* Dive = LoadMontage(*this, TEXT("AM_Dragon_DiveSlam")))
	{
		const int32 Loop = Dive->GetSectionIndex(TEXT("Loop"));
		if (TestNotEqual(TEXT("The dive has a section Loop"), Loop, static_cast<int32>(INDEX_NONE)))
		{
			TestEqual(TEXT("The beats in Loop"), static_cast<int32>(Algo::CountIf(FindExecuted(*Dive, Beat), [Dive, Loop](float Time) { return Dive->GetSectionIndexFromPosition(Time) == Loop; })), 1);
		}
	}

	const UAnimMontage* Fireballs = LoadMontage(*this, TEXT("AM_Dragon_RearingFireballs"));
	if (!Fireballs)
	{
		return false;
	}
	const TArray<float> Beats = FindExecuted(*Fireballs, Beat);
	const float BeatSeconds = BFTestCues::ReadWaveSeconds(Beat);
	int32 Shots = 0;
	for (const FAnimNotifyEvent& Notify : Fireballs->Notifies)
	{
		if (Cast<UBFAnimNotify_BossProjectile>(Notify.Notify))
		{
			++Shots;
			const float Shot = Notify.GetTriggerTime();
			TestEqual(FString::Printf(TEXT("One beat sounds as the fireball leaves at %.2f s"), Shot), static_cast<int32>(Algo::CountIf(Beats, [Shot, BeatSeconds](float Start) { return Start < Shot && Shot < Start + BeatSeconds; })), 1);
		}
	}
	TestEqual(TEXT("The shots"), Shots, 3);
	// An attack may leave shots out.
	for (const TCHAR* const Section : { TEXT("Loop1"), TEXT("Loop2"), TEXT("Loop3") })
	{
		const int32 Index = Fireballs->GetSectionIndex(Section);
		TestEqual(FString::Printf(TEXT("The beats in %s"), Section), static_cast<int32>(Algo::CountIf(Beats, [Fireballs, Index](float Time) { return Fireballs->GetSectionIndexFromPosition(Time) == Index; })), 1);
	}
	return true;
}

bool FBFDragonDeathFallSoundTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonSoundTestData;

	const FGameplayTag Fall = BFGameplayTags::GameplayCue_Dragon_DeathFall;
	TestTrue(TEXT("The fall is heard"), IsHeard(*this, Fall));
	const UAnimMontage* Montage = LoadMontage(*this, TEXT("AM_Dragon_Death"));
	if (!Montage)
	{
		return false;
	}
	TArray<float> Starts;
	for (const FAnimNotifyEvent& Notify : Montage->Notifies)
	{
		const UBFAnimNotify_GameplayCue* Cue = Cast<UBFAnimNotify_GameplayCue>(Notify.Notify);
		if (Cue && Cue->CueTag == Fall)
		{
			Starts.Add(Notify.GetTriggerTime());
			TestFalse(TEXT("The sound comes from under the body"), Cue->FloorBone.IsNone());
			TestTrue(TEXT("The dust lies along the body whichever way the dragon faces"), Cue->bTurnWithOwner);
		}
	}
	TestEqual(TEXT("A notify state would end with the montage and cut the sound"), FindActive(*Montage, Fall).Num(), 0);
	if (TestEqual(TEXT("The dragon falls once"), Starts.Num(), 1))
	{
		TestTrue(TEXT("The sound rings on past the end of the montage"), Starts[0] + BFTestCues::ReadWaveSeconds(Fall) > Montage->GetPlayLength());
	}
	return true;
}

bool FBFDragonFireballFlightSoundTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonSoundTestData;

	constexpr float MaxFadeSeconds = 0.1f;
	// Places on the way from the mouth to the player, in cm from the camera.
	constexpr float AtMouth = 2250.f;
	constexpr float Halfway = 1350.f;
	constexpr float AtPlayer = 450.f;

	const FGameplayTag Flight = BFGameplayTags::GameplayCue_Dragon_Fireball;
	TestTrue(TEXT("The flight is heard"), IsHeard(*this, Flight));
	const float Fade = BFTestCues::ReadLoopingFadeOutSeconds(Flight);
	TestTrue(FString::Printf(TEXT("The sound dies away at once, without a click (%.3f s)"), Fade), Fade > 0.f && Fade <= MaxFadeSeconds);
	const TArray<const USoundBase*> Sounds = BFTestCues::ReadSounds(Flight);
	if (!TestEqual(TEXT("The flight has one sound"), Sounds.Num(), 1) || !TestNotNull(TEXT("It loads"), Sounds[0]) || !TestNotNull(TEXT("It has an attenuation"), Sounds[0]->AttenuationSettings.Get()))
	{
		return false;
	}
	TestFalse(TEXT("The sound goes on for as long as the ball flies"), Sounds[0]->IsOneShot());
	const FSoundAttenuationSettings& Attenuation = Sounds[0]->AttenuationSettings->Attenuation;
	const auto GetVolume = [&Attenuation](float Distance) { return Attenuation.Evaluate(FTransform::Identity, FVector(Distance, 0.f, 0.f)); };
	TestTrue(TEXT("The ball is heard as it leaves the mouth"), GetVolume(AtMouth) > 0.f);
	TestTrue(TEXT("The ball is louder halfway than at the mouth"), GetVolume(Halfway) > GetVolume(AtMouth));
	TestTrue(TEXT("The ball is louder at the player than halfway"), GetVolume(AtPlayer) > GetVolume(Halfway));
	return true;
}

bool FBFDragonBreathEndSoundTest::RunTest(const FString& Parameters)
{
	for (const FGameplayTag& Flame : { FGameplayTag(BFGameplayTags::GameplayCue_Dragon_Breath), FGameplayTag(BFGameplayTags::GameplayCue_Dragon_FlameSweep),
		FGameplayTag(BFGameplayTags::GameplayCue_Dragon_BackJumpBreath), FGameplayTag(BFGameplayTags::GameplayCue_Dragon_RushCombo) })
	{
		const TArray<const USoundBase*> Ends = BFTestCues::ReadEndSounds(Flame);
		if (TestEqual(Flame.ToString() + TEXT(": one sound as the flame stops"), Ends.Num(), 1) && TestNotNull(Flame.ToString() + TEXT(": the sound loads"), Ends[0]))
		{
			TestTrue(Flame.ToString() + TEXT(": the sound ends by itself"), Ends[0]->IsOneShot());
			TestNotNull(Flame.ToString() + TEXT(": the sound comes from its place"), Ends[0]->AttenuationSettings.Get());
		}
	}
	return true;
}

bool FBFDragonBreathCutSoundTest::RunTest(const FString& Parameters)
{
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float MaxBreathWaitSeconds = 8.f;
	// The montages take their cues off in the frame after they stop. This is longer, so a sound that comes late is seen too.
	constexpr float WatchSeconds = 0.5f;
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const BreathPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_LineBreath.DA_Dragon_Attack_LineBreath");

	FBFTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABFPlayerCharacter* Player = World.Get()->SpawnActor<ABFPlayerCharacter>(LoadClass<ABFPlayerCharacter>(nullptr, BFTestWorldData::PlayerBlueprintClassPath),
		FTransform(FRotator(0.f, 180.f, 0.f), FVector(1400.f, 0.f, 0.f)), Params);
	Params.CustomPreSpawnInitialization = [](AActor* Actor)
	{
		ABFBossCharacter* Boss = CastChecked<ABFBossCharacter>(Actor);
		Boss->bStartAIOnBeginPlay = false;
		Boss->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	};
	ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(LoadClass<ABFBossCharacter>(nullptr, DragonClassPath), FTransform(FVector(0.f, 0.f, 400.f)), Params);
	const UBFBossAttackDefinition* Breath = LoadObject<UBFBossAttackDefinition>(nullptr, BreathPath);
	const TArray<const USoundBase*> Burning = BFTestCues::ReadSounds(BFGameplayTags::GameplayCue_Dragon_Breath);
	const TArray<const USoundBase*> Ends = BFTestCues::ReadEndSounds(BFGameplayTags::GameplayCue_Dragon_Breath);
	if (!TestNotNull(TEXT("The player spawns"), Player) || !TestTrue(TEXT("There is a floor"), World.StandOnFloor(*Player)) || !TestNotNull(TEXT("The dragon spawns"), Dragon)
		|| !TestNotNull(TEXT("The breath loads"), Breath) || !TestEqual(TEXT("The breath has one sound"), Burning.Num(), 1) || !TestEqual(TEXT("The breath has one end"), Ends.Num(), 1))
	{
		return false;
	}
	Dragon->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	UBFAbilitySystemComponent* ASC = Dragon->GetBFAbilitySystemComponent();
	const auto FindSound = [Dragon](const USoundBase* Sound)
	{
		TInlineComponentArray<UAudioComponent*> Components(Dragon);
		UAudioComponent* const* Found = Components.FindByPredicate([Sound](const UAudioComponent* Component) { return Component->Sound == Sound; });
		return Found ? *Found : nullptr;
	};
	const auto Tick = [&World]()
	{
		++GFrameCounter;
		World.Get()->Tick(LEVELTICK_All, TickSeconds);
	};

	struct FCut
	{
		const TCHAR* Name;
		TFunction<void()> Cut;
		bool bEndIsHeard;
	};
	// The breath after the retry uses the same cue actor, so it shows that the retry is forgotten.
	const FCut Cuts[] = {
		{ TEXT("Cut by a retry"), [Dragon]() { Dragon->ResetForRetry(); }, false },
		{ TEXT("Interrupted after a retry"), [ASC]() { ASC->CancelAllAbilities(); }, true },
		{ TEXT("Cut by a retry again"), [Dragon]() { Dragon->ResetForRetry(); }, false },
		// The tree of a dead dragon goes to Dead, which plays the death.
		{ TEXT("Cut by death"), [Dragon, ASC]() { ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), 0.f); Dragon->GetStateTreeAI()->StartLogic(); }, true },
	};
	for (const FCut& Cut : Cuts)
	{
		if (!TestTrue(FString::Printf(TEXT("%s: the breath starts"), Cut.Name), Dragon->GetCombat()->StartAttack(Player, Breath)))
		{
			return false;
		}
		for (float Seconds = 0.f; Seconds < MaxBreathWaitSeconds && !FindSound(Burning[0]); Seconds += TickSeconds)
		{
			Tick();
		}
		if (!TestNotNull(FString::Printf(TEXT("%s: the flame burns"), Cut.Name), FindSound(Burning[0])))
		{
			return false;
		}
		TestNull(FString::Printf(TEXT("%s: no end is heard before the cut"), Cut.Name), FindSound(Ends[0]));
		Cut.Cut();
		bool bHeard = false;
		for (float Seconds = 0.f; Seconds < WatchSeconds; Seconds += TickSeconds)
		{
			Tick();
			bHeard |= FindSound(Ends[0]) != nullptr;
		}
		TestEqual(FString::Printf(TEXT("%s: the end is heard"), Cut.Name), bHeard, Cut.bEndIsHeard);
		for (const USoundBase* Sound : { Burning[0], Ends[0] })
		{
			if (UAudioComponent* Left = FindSound(Sound))
			{
				Left->DestroyComponent();
			}
		}
	}
	Dragon->GetStateTreeAI()->StopLogic(TEXT("Test end"));
	return true;
}

#endif
