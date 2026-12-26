#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAnimNotify_GameplayCue.h"
#include "AbilitySystem/BFAnimNotifyState_HitWindow.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Algo/Count.h"
#include "Animation/AnimMontage.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Boss/BFAnimNotify_BossProjectile.h"
#include "Boss/BFAnimNotifyState_BossProjectile.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossProjectileDefinition.h"
#include "Sound/SoundBase.h"
#include "Tests/BFTestCues.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonAttackSoundTest, "BossFight.Dragon.Sound.EveryAttackIsHeard",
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

	// The spans of the montage's sounding cues in the order they start. A step, a jump or a voice is not the sound of a strike.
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
				|| Tag == BFGameplayTags::GameplayCue_Dragon_RearUp;
			const bool bVoice = Tag.ToString().StartsWith(TEXT("GameplayCue.Dragon.Voice.")) && !Tag.ToString().StartsWith(TEXT("GameplayCue.Dragon.Voice.Roar."));
			if (Tag.IsValid() && !bBody && !bVoice && IsHeard(Test, Tag))
			{
				Spans.Emplace(Notify.GetTriggerTime(), Active ? Notify.GetEndTriggerTime() : Notify.GetTriggerTime());
			}
		}
		Spans.Sort([](const FFloatInterval& A, const FFloatInterval& B) { return A.Min < B.Min; });
		return Spans;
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

#endif
