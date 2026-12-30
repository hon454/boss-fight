#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFGameplayCueNotify_PlayerHit.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFDamageApplication.h"
#include "GameplayEffect.h"
#include "Sound/SoundBase.h"
#include "Tests/BFTestCues.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonHitSoundTest, "BossFight.HitSound.DragonClawsCutThePlayer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFireHitCueTest, "BossFight.HitSound.OnlyFireBurnsThePlayer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFProtectedHitCueTest, "BossFight.HitSound.HPProtectionKeepsTheHitCues",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSwordHitSoundTest, "BossFight.HitSound.SwordCutsTheDragon",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFHitSoundTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const DamageEffectClassPath = TEXT("/Game/_BossFight/Shared/GE_Damage.GE_Damage_C");
	const TCHAR* const FirstLightAttackPath = TEXT("/Game/_BossFight/Player/Data/DA_Player_AttackLight_1.DA_Player_AttackLight_1");

	TArray<const UBFAttackDefinition*> LoadDragonHits()
	{
		const FName DataPath = TEXT("/Game/_BossFight/Dragon/Data");
		FARFilter Filter;
		Filter.PackagePaths.Add(DataPath);
		Filter.ClassPaths.Add(UBFAttackDefinition::StaticClass()->GetClassPathName());
		TArray<FAssetData> Assets;
		IAssetRegistry& AssetRegistry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
		AssetRegistry.ScanPathsSynchronous({ DataPath.ToString() });
		AssetRegistry.GetAssets(Filter, Assets);
		TArray<const UBFAttackDefinition*> Hits;
		for (const FAssetData& Asset : Assets)
		{
			Hits.Add(CastChecked<UBFAttackDefinition>(Asset.GetAsset()));
		}
		return Hits;
	}

	struct FFighters
	{
		FBFTestWorld World;
		ABFPlayerCharacter* Player = nullptr;
		ABFBossCharacter* Dragon = nullptr;
		UClass* DamageEffect = nullptr;

		bool Spawn(FAutomationTestBase& Test)
		{
			UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, BFTestWorldData::PlayerBlueprintClassPath);
			UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
			DamageEffect = LoadClass<UGameplayEffect>(nullptr, DamageEffectClassPath);
			if (!Test.TestNotNull(TEXT("The player loads"), PlayerClass) || !Test.TestNotNull(TEXT("The dragon loads"), DragonClass) || !Test.TestNotNull(TEXT("The damage loads"), DamageEffect))
			{
				return false;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Player = World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform::Identity, Params);
			Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform(FRotator(0.f, 180.f, 0.f), FVector(1000.f, 0.f, 0.f)), Params);
			return Test.TestNotNull(TEXT("The player spawns"), Player) && Test.TestNotNull(TEXT("The dragon spawns"), Dragon);
		}
	};
}

bool FBFDragonHitSoundTest::RunTest(const FString& Parameters)
{
	using namespace BFHitSoundTestData;

	const FName Claws[] = { TEXT("DA_Dragon_RightClawSwipeHit"), TEXT("DA_Dragon_LeftClawSwipeHit"), TEXT("DA_Dragon_TurnLeftClawSwipeHit"), TEXT("DA_Dragon_TurnRightClawSwipeHit"),
		TEXT("DA_Dragon_RightClawAndBiteComboHit"), TEXT("DA_Dragon_RushComboHit") };
	int32 ClawsChecked = 0;
	for (const UBFAttackDefinition* Attack : LoadDragonHits())
	{
		const FString Name = Attack->GetName();
		FFighters Fighters;
		if (!Fighters.Spawn(*this))
		{
			return false;
		}
		const BFTestCues::FRecorder Cues(*Fighters.Player);
		const EBFAttackHitResult Result = BFDamageApplication::ApplyAttackDamage(*Fighters.Dragon->GetBFAbilitySystemComponent(), *Fighters.Player->GetBFAbilitySystemComponent(),
			Fighters.DamageEffect, *Attack, 1.f, nullptr);
		TestTrue(Name + TEXT(" lands"), Result == EBFAttackHitResult::Hit);

		const bool bClaw = MakeArrayView(Claws).Contains(Attack->GetFName());
		ClawsChecked += bClaw ? 1 : 0;
		TestEqual(Name + TEXT(": slash cues"), Cues.Find(BFGameplayTags::GameplayCue_Hit_Slash).Num(), bClaw ? 1 : 0);
		const TArray<BFTestCues::FRecorder::FCue> Answers = Cues.Find(BFGameplayTags::GameplayCue_Player_Hit_Stagger);
		if (!bClaw || !TestEqual(Name + TEXT(": the player answers once"), Answers.Num(), 1))
		{
			continue;
		}
		const UClass* AnswerClass = LoadClass<UBFGameplayCueNotify_PlayerHit>(nullptr, TEXT("/Game/_BossFight/Player/Cues/GC_Player_Hit_Stagger.GC_Player_Hit_Stagger_C"));
		if (!TestNotNull(TEXT("The answer tells a cut from a strike"), AnswerClass))
		{
			return false;
		}
		const UBFGameplayCueNotify_PlayerHit* Answer = GetDefault<UBFGameplayCueNotify_PlayerHit>(AnswerClass);
		const TArray<const USoundBase*> CutSounds = BFTestCues::ReadSounds(Answer->SelectBurstEffects(Answers[0].Parameters));
		const TArray<const USoundBase*> StrikeSounds = BFTestCues::ReadSounds(Answer->SelectBurstEffects(FGameplayCueParameters()));
		if (TestEqual(Name + TEXT(": the player gives one sound"), CutSounds.Num(), 1) && TestEqual(TEXT("A strike gives one sound"), StrikeSounds.Num(), 1))
		{
			TestTrue(Name + TEXT(": the sound is the voice alone"), CutSounds[0] && CutSounds[0]->GetName().Contains(TEXT("Grunt")));
			TestTrue(TEXT("A strike still sounds on the armor"), StrikeSounds[0] && !StrikeSounds[0]->GetName().Contains(TEXT("Grunt")));
		}
	}
	TestEqual(TEXT("Claws checked"), ClawsChecked, static_cast<int32>(UE_ARRAY_COUNT(Claws)));
	return true;
}

bool FBFFireHitCueTest::RunTest(const FString& Parameters)
{
	using namespace BFHitSoundTestData;

	enum class ECase : uint8 { Lands, Kills, Dodged };
	int32 FireChecked = 0;
	for (const UBFAttackDefinition* Attack : LoadDragonHits())
	{
		const bool bFire = Attack->DamageType == EBFDamageType::Fire;
		FireChecked += bFire ? 1 : 0;
		for (const ECase Case : { ECase::Lands, ECase::Kills, ECase::Dodged })
		{
			FFighters Fighters;
			if (!Fighters.Spawn(*this))
			{
				return false;
			}
			UBFAbilitySystemComponent& PlayerASC = *Fighters.Player->GetBFAbilitySystemComponent();
			if (Case == ECase::Kills)
			{
				PlayerASC.SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), 1.f);
			}
			if (Case == ECase::Dodged)
			{
				PlayerASC.AddLooseGameplayTag(BFGameplayTags::State_IFrames);
			}
			const BFTestCues::FRecorder Cues(*Fighters.Player);
			BFDamageApplication::ApplyAttackDamage(*Fighters.Dragon->GetBFAbilitySystemComponent(), PlayerASC, Fighters.DamageEffect, *Attack, 1.f, nullptr);
			const FString What = Attack->GetName() + (Case == ECase::Lands ? TEXT(" lands") : Case == ECase::Kills ? TEXT(" kills") : TEXT(" is dodged"));
			TestEqual(What + TEXT(": fire hit cues"), Cues.Find(BFGameplayTags::GameplayCue_Hit_Fire).Num(), bFire && Case != ECase::Dodged ? 1 : 0);
			TestEqual(What + TEXT(": pain voices"), Cues.Find(FGameplayTag::RequestGameplayTag(TEXT("GameplayCue.Player.Hit"))).Num(), Case == ECase::Lands ? 1 : 0);
			TestEqual(What + TEXT(": death cries"), Cues.Find(BFGameplayTags::GameplayCue_Player_Death).Num(), Case == ECase::Kills ? 1 : 0);
		}
	}
	TestTrue(TEXT("The dragon has fire attacks"), FireChecked > 0);
	return true;
}

bool FBFProtectedHitCueTest::RunTest(const FString& Parameters)
{
	using namespace BFHitSoundTestData;

	enum class ECase : uint8 { Lands, Guarded, Dodged };
	const auto Protect = [](const ABFCharacterBase& Character, EBFHPProtection Protection)
	{
		const_cast<UBFCombatAttributeSet*>(Character.GetBFAbilitySystemComponent()->GetSet<UBFCombatAttributeSet>())->SetHPProtection(Protection);
	};
	int32 SlashChecked = 0;
	int32 FireChecked = 0;
	for (const UBFAttackDefinition* Attack : LoadDragonHits())
	{
		const bool bSlash = Attack->Contact == EBFAttackContact::Slash;
		const bool bFire = Attack->DamageType == EBFDamageType::Fire;
		if (!bSlash && !bFire)
		{
			continue;
		}
		SlashChecked += bSlash ? 1 : 0;
		FireChecked += bFire ? 1 : 0;
		for (const ECase Case : { ECase::Lands, ECase::Guarded, ECase::Dodged })
		{
			FFighters Fighters;
			if (!Fighters.Spawn(*this))
			{
				return false;
			}
			UBFAbilitySystemComponent& PlayerASC = *Fighters.Player->GetBFAbilitySystemComponent();
			Protect(*Fighters.Player, EBFHPProtection::KeepHP);
			if (Case != ECase::Lands)
			{
				PlayerASC.AddLooseGameplayTag(Case == ECase::Guarded ? BFGameplayTags::State_Guard : BFGameplayTags::State_IFrames);
			}
			const float HPBefore = PlayerASC.GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
			const BFTestCues::FRecorder Cues(*Fighters.Player);
			const EBFAttackHitResult Result = BFDamageApplication::ApplyAttackDamage(*Fighters.Dragon->GetBFAbilitySystemComponent(), PlayerASC, Fighters.DamageEffect, *Attack, 1.f, nullptr);
			const FString What = Attack->GetName() + (Case == ECase::Lands ? TEXT(" lands") : Case == ECase::Guarded ? TEXT(" is guarded") : TEXT(" is dodged"));
			TestTrue(What, Result == (Case == ECase::Lands ? EBFAttackHitResult::Hit : Case == ECase::Guarded ? EBFAttackHitResult::Guarded : EBFAttackHitResult::Negated));
			TestEqual(What + TEXT(": HP"), PlayerASC.GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), HPBefore);
			TestEqual(What + TEXT(": slash cues"), Cues.Find(BFGameplayTags::GameplayCue_Hit_Slash).Num(), bSlash && Case == ECase::Lands ? 1 : 0);
			TestEqual(What + TEXT(": fire hit cues"), Cues.Find(BFGameplayTags::GameplayCue_Hit_Fire).Num(), bFire && Case == ECase::Lands ? 1 : 0);
		}
	}
	TestTrue(TEXT("The dragon has attacks that cut and attacks that burn"), SlashChecked > 0 && FireChecked > 0);

	const UBFAttackDefinition* Sword = LoadObject<UBFAttackDefinition>(nullptr, FirstLightAttackPath);
	FFighters Fighters;
	if (!TestNotNull(TEXT("The sword attack loads"), Sword) || !Fighters.Spawn(*this))
	{
		return false;
	}
	UBFAbilitySystemComponent& DragonASC = *Fighters.Dragon->GetBFAbilitySystemComponent();
	Protect(*Fighters.Dragon, EBFHPProtection::KeepAboveZero);
	DragonASC.SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), 1.f);
	const BFTestCues::FRecorder Cues(*Fighters.Dragon);
	BFDamageApplication::ApplyAttackDamage(*Fighters.Player->GetBFAbilitySystemComponent(), DragonASC, Fighters.DamageEffect, *Sword, 1.f, nullptr);
	TestEqual(TEXT("The sword on an undying dragon with 1 HP: slash cues"), Cues.Find(BFGameplayTags::GameplayCue_Hit_Slash).Num(), 1);
	return true;
}

bool FBFSwordHitSoundTest::RunTest(const FString& Parameters)
{
	using namespace BFHitSoundTestData;

	TSet<const UBFAttackDefinition*> Checked;
	for (const UBFAttackDefinition* Attack = LoadObject<UBFAttackDefinition>(nullptr, FirstLightAttackPath); Attack && !Checked.Contains(Attack); Attack = Attack->NextLightAttack)
	{
		Checked.Add(Attack);
		FFighters Fighters;
		if (!Fighters.Spawn(*this))
		{
			return false;
		}
		const BFTestCues::FRecorder Cues(*Fighters.Dragon);
		BFDamageApplication::ApplyAttackDamage(*Fighters.Player->GetBFAbilitySystemComponent(), *Fighters.Dragon->GetBFAbilitySystemComponent(), Fighters.DamageEffect, *Attack, 1.f, nullptr);
		TestEqual(Attack->GetName() + TEXT(": slash cues"), Cues.Find(BFGameplayTags::GameplayCue_Hit_Slash).Num(), 1);
	}
	TestTrue(TEXT("The combo has attacks"), Checked.Num() > 1);
	return true;
}

#endif
