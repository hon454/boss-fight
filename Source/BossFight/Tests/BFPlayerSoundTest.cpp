#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFLockOnComponent.h"
#include "Combat/BFLockOnSettings.h"
#include "Components/AudioComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Sound/SoundWave.h"
#include "Tests/BFTestCues.h"
#include "Tests/BFTestLockOnTarget.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnSoundTest, "BossFight.PlayerSound.LockOn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFGuardRaiseSoundTest, "BossFight.PlayerSound.GuardRaise",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFAshSoundTest, "BossFight.PlayerSound.AshEndsWithRetry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFPlayerSoundAssetTest, "BossFight.PlayerSound.Assets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFPlayerSoundTestData
{
	constexpr float TickSeconds = 1.f / 60.f;
	const TCHAR* const AshWavePath = TEXT("/Game/_BossFight/Player/Audio/Death/SW_Player_Death_Ash.SW_Player_Death_Ash");
	const TCHAR* const RollWavePath = TEXT("/Game/_BossFight/Player/Audio/Roll/SW_Player_DodgeRoll.SW_Player_DodgeRoll");

	struct FFixture
	{
		FBFTestWorld World;
		ABFPlayerCharacter* Player = nullptr;

		bool Spawn(FAutomationTestBase& Test)
		{
			UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, BFTestWorldData::PlayerBlueprintClassPath);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Player = PlayerClass ? World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform::Identity, Params) : nullptr;
			APlayerController* Controller = World.Spawn<APlayerController>();
			if (!Test.TestNotNull(TEXT("The player spawns"), Player) || !Test.TestNotNull(TEXT("The controller spawns"), Controller))
			{
				return false;
			}
			Player->GetCharacterMovement()->GravityScale = 0.f;
			Player->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Controller->SetAsLocalPlayerController();
			Controller->Possess(Player);
			AdvanceFor(0.5);
			return true;
		}

		void AdvanceFor(double Seconds)
		{
			for (int32 Left = FMath::CeilToInt32(Seconds / TickSeconds); Left > 0; --Left)
			{
				++GFrameCounter;
				World.Get()->Tick(LEVELTICK_All, TickSeconds);
			}
		}

		void Die() const
		{
			FGameplayEventData Death;
			Player->GetBFAbilitySystemComponent()->HandleGameplayEvent(BFGameplayTags::Event_Death, &Death);
		}

		UAudioComponent* FindSound(const USoundBase* Sound) const
		{
			TInlineComponentArray<UAudioComponent*> Components(Player);
			UAudioComponent* const* Found = Components.FindByPredicate([Sound](const UAudioComponent* Component) { return Component->Sound == Sound && Component->IsPlaying(); });
			return Found ? *Found : nullptr;
		}
	};
}

bool FBFLockOnSoundTest::RunTest(const FString& Parameters)
{
	using namespace BFPlayerSoundTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	UBFLockOnComponent& LockOn = *Fixture.Player->GetLockOn();
	const BFTestCues::FRecorder Cues(*Fixture.Player);
	const auto ExpectCues = [this, &Cues](const TCHAR* What, int32 Acquired, int32 Switched, int32 Released)
	{
		TestEqual(FString(What) + TEXT(": Acquire cues"), Cues.Find(BFGameplayTags::GameplayCue_Player_LockOn_Acquire).Num(), Acquired);
		TestEqual(FString(What) + TEXT(": Switch cues"), Cues.Find(BFGameplayTags::GameplayCue_Player_LockOn_Switch).Num(), Switched);
		TestEqual(FString(What) + TEXT(": Release cues"), Cues.Find(BFGameplayTags::GameplayCue_Player_LockOn_Release).Num(), Released);
	};

	LockOn.ToggleLockOn();
	ExpectCues(TEXT("Nothing to lock on"), 0, 0, 0);

	const FVector Near(1000.f, -100.f, 0.f);
	ABFTestLockOnTarget* Target = ABFTestLockOnTarget::SpawnTestTarget(Fixture.World.Get(), nullptr, FTransform(Near), { NAME_None });
	ABFTestLockOnTarget* Other = ABFTestLockOnTarget::SpawnTestTarget(Fixture.World.Get(), nullptr, FTransform(FVector(1000.f, 300.f, 0.f)), { NAME_None });
	if (!TestNotNull(TEXT("The target spawns"), Target) || !TestNotNull(TEXT("The other target spawns"), Other))
	{
		return false;
	}
	LockOn.ToggleLockOn();
	TestTrue(TEXT("The lock-on takes the target"), LockOn.GetTarget() == Target);
	ExpectCues(TEXT("Locked on"), 1, 0, 0);
	Fixture.AdvanceFor(0.5);
	LockOn.AddSwitchMouseYaw(LockOn.Settings->SwitchMouseYawDegrees + 1.f);
	TestTrue(TEXT("The lock-on moves to the other target"), LockOn.GetTarget() == Other);
	ExpectCues(TEXT("Switched"), 1, 1, 0);
	LockOn.ToggleLockOn();
	TestFalse(TEXT("The player lets go"), LockOn.IsLockedOn());
	ExpectCues(TEXT("Let go"), 1, 1, 1);

	LockOn.ToggleLockOn();
	LockOn.GetTarget()->SetActorLocation(FVector(LockOn.Settings->BreakDistance + 1000.f, 0.f, 0.f));
	Fixture.AdvanceFor(0.1);
	TestFalse(TEXT("The distance ends the lock-on"), LockOn.IsLockedOn());
	ExpectCues(TEXT("Out of reach"), 2, 1, 2);
	Target->SetActorLocation(Near);

	LockOn.ToggleLockOn();
	TestTrue(TEXT("The player locks on before a retry"), LockOn.IsLockedOn());
	Fixture.Player->Respawn();
	TestFalse(TEXT("A retry ends the lock-on"), LockOn.IsLockedOn());
	ExpectCues(TEXT("Retry"), 3, 1, 2);

	Fixture.AdvanceFor(0.5);
	LockOn.ToggleLockOn();
	TestTrue(TEXT("The player locks on before the death"), LockOn.IsLockedOn());
	Fixture.Die();
	Fixture.AdvanceFor(0.1);
	TestFalse(TEXT("The death ends the lock-on"), LockOn.IsLockedOn());
	ExpectCues(TEXT("Death"), 4, 1, 2);
	return true;
}

bool FBFGuardRaiseSoundTest::RunTest(const FString& Parameters)
{
	using namespace BFPlayerSoundTestData;

	FFixture Fixture;
	if (!Fixture.Spawn(*this))
	{
		return false;
	}
	const BFTestCues::FRecorder Cues(*Fixture.Player);
	for (int32 Raise = 1; Raise <= 3; ++Raise)
	{
		Fixture.Player->InputTagPressed(BFGameplayTags::InputTag_Guard);
		Fixture.AdvanceFor(0.5);
		TestTrue(TEXT("The guard is up"), Fixture.Player->GetBFAbilitySystemComponent()->HasMatchingGameplayTag(BFGameplayTags::State_Guard));
		TestEqual(TEXT("A guard held up sounds once"), Cues.Find(BFGameplayTags::GameplayCue_Player_GuardRaise).Num(), Raise);
		Fixture.Player->InputTagReleased(BFGameplayTags::InputTag_Guard);
		Fixture.AdvanceFor(0.1);
	}
	TestEqual(TEXT("Lowering the guard is silent"), Cues.Find(BFGameplayTags::GameplayCue_Player_GuardRaise).Num(), 3);
	TestEqual(TEXT("Raising it is not a block"), Cues.Find(BFGameplayTags::GameplayCue_Player_GuardHit).Num(), 0);
	return true;
}

bool FBFAshSoundTest::RunTest(const FString& Parameters)
{
	using namespace BFPlayerSoundTestData;

	const USoundWave* Ash = LoadObject<USoundWave>(nullptr, AshWavePath);
	FFixture Fixture;
	if (!TestNotNull(TEXT("The ash wave loads"), Ash) || !Fixture.Spawn(*this))
	{
		return false;
	}
	const UBFAbilitySystemComponent& ASC = *Fixture.Player->GetBFAbilitySystemComponent();
	const auto IsDissolving = [&ASC]() { return ASC.IsGameplayCueActive(BFGameplayTags::GameplayCue_Player_Death_Dissolve); };
	Fixture.Die();
	for (double Waited = 0.0; !IsDissolving() && Waited < 10.0; Waited += TickSeconds)
	{
		TestNull(TEXT("No ash sound before the dissolve"), Fixture.FindSound(Ash));
		Fixture.AdvanceFor(TickSeconds);
	}
	TestTrue(TEXT("The dissolve starts"), IsDissolving());
	const UAudioComponent* Sound = Fixture.FindSound(Ash);
	if (!TestNotNull(TEXT("The ash sound starts with the dissolve"), Sound))
	{
		return false;
	}
	TestFalse(TEXT("The ash sound stops with a paused game"), Sound->bIsUISound);
	Fixture.AdvanceFor(0.5);
	TestNotNull(TEXT("The ash sound plays on"), Fixture.FindSound(Ash));
	Fixture.Player->Respawn();
	TestNull(TEXT("A retry leaves no ash sound"), Fixture.FindSound(Ash));
	return true;
}

bool FBFPlayerSoundAssetTest::RunTest(const FString& Parameters)
{
	using namespace BFPlayerSoundTestData;

	const USoundWave* Roll = LoadObject<USoundWave>(nullptr, RollWavePath);
	if (!TestNotNull(TEXT("The roll wave loads"), Roll))
	{
		return false;
	}
	const auto FindWave = [this](const FGameplayTag& CueTag) -> const USoundWave*
	{
		const TArray<const USoundBase*> Sounds = BFTestCues::ReadSounds(CueTag);
		const USoundWave* Wave = Sounds.Num() == 1 ? Cast<USoundWave>(Sounds[0]) : nullptr;
		TestNotNull(CueTag.ToString() + TEXT(" plays one wave"), Wave);
		return Wave;
	};
	const USoundWave* Acquire = FindWave(BFGameplayTags::GameplayCue_Player_LockOn_Acquire);
	const USoundWave* Switch = FindWave(BFGameplayTags::GameplayCue_Player_LockOn_Switch);
	const USoundWave* Release = FindWave(BFGameplayTags::GameplayCue_Player_LockOn_Release);
	const USoundWave* Guard = FindWave(BFGameplayTags::GameplayCue_Player_GuardRaise);
	if (!Acquire || !Switch || !Release || !Guard)
	{
		return false;
	}
	TestTrue(TEXT("Moving the lock-on is softer than locking on"), Switch->Volume < Acquire->Volume);
	TestTrue(TEXT("Raising the guard again takes the place of its own sound"), Guard->bOverrideConcurrency && Guard->ConcurrencyOverrides.MaxCount == 1
		&& Guard->ConcurrencyOverrides.ResolutionRule == EMaxConcurrentResolutionRule::StopOldest);

	// A wave that is not in memory yet starts late the first time.
	IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
	for (const TCHAR* const Folder : { TEXT("LockOn"), TEXT("Guard"), TEXT("Death"), TEXT("Hit") })
	{
		const FString Path = FString(TEXT("/Game/_BossFight/Player/Audio/")) + Folder;
		FARFilter Filter;
		Filter.PackagePaths.Add(FName(Path));
		Filter.ClassPaths.Add(USoundWave::StaticClass()->GetClassPathName());
		TArray<FAssetData> Assets;
		AssetRegistry.ScanPathsSynchronous({ Path });
		AssetRegistry.GetAssets(Filter, Assets);
		TestTrue(Path + TEXT(" has waves"), Assets.Num() > 0);
		for (const FAssetData& Asset : Assets)
		{
			const USoundWave* Wave = CastChecked<USoundWave>(Asset.GetAsset());
			TestTrue(Wave->GetName() + TEXT(" loads whole with its cue"), Wave->LoadingBehavior == ESoundWaveLoadingBehavior::ForceInline);
			TestTrue(Wave->GetName() + TEXT(" is in the sound class of the other effects"), Wave->SoundClassObject == Roll->SoundClassObject);
		}
	}
	return true;
}

#endif
