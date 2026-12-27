#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFDamageExecution.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "BFCheatSubsystem.h"
#include "BFTuningApply.h"
#include "BFTuningNames.h"
#include "BFTuningSession.h"
#include "BFTuningSubsystem.h"
#include "BossFightTuning.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Components/DecalComponent.h"
#include "Combat/BFCombatSettings.h"
#include "Combat/BFShieldDefinition.h"
#include "Combat/BFWeaponDefinition.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "Materials/MaterialInterface.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningApplyTest, "BossFight.Tuning.ApplyAgain", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningNamesTest, "BossFight.Tuning.Names", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningWorldEndTest, "BossFight.Tuning.WorldEndPutsBack", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCheatInvulnerabilityTest, "BossFight.Tuning.Cheats.Invulnerability", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCheatRetryTest, "BossFight.Tuning.Cheats.StayAfterRetry", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFCheatTestData
{
	const FGameplayAttribute HP = UBFCombatAttributeSet::GetHPAttribute();
	const FGameplayAttribute MaxHP = UBFCombatAttributeSet::GetMaxHPAttribute();
	const FGameplayAttribute Flask = UBFPlayerAttributeSet::GetFlaskChargesAttribute();

	struct FCheatScene
	{
		bool Start(FAutomationTestBase& Test)
		{
			UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, BFTestWorldData::PlayerBlueprintClassPath);
			UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C"));
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Player = PlayerClass ? World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform::Identity, Params) : nullptr;
			Params.CustomPreSpawnInitialization = [](AActor* Actor)
			{
				CastChecked<ABFBossCharacter>(Actor)->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
				CastChecked<ABFBossCharacter>(Actor)->bStartAIOnBeginPlay = false;
			};
			Dragon = DragonClass ? World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform(FVector(3000.0, 0.0, 0.0)), Params) : nullptr;
			Cheats = World.Get()->GetSubsystem<UBFCheatSubsystem>();
			if (!Test.TestTrue(TEXT("The player, the dragon and the cheats are there"), Player && Dragon && Cheats))
			{
				return false;
			}
			Dragon->GetCharacterMovement()->GravityScale = 0.f;
			PlayerASC = Player->GetAbilitySystemComponent();
			DragonASC = Dragon->GetAbilitySystemComponent();
			return true;
		}

		static void Hit(UAbilitySystemComponent& Source, UAbilitySystemComponent& Target, float Multiplier)
		{
			UGameplayEffect* Effect = NewObject<UGameplayEffect>();
			Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
			Effect->Executions.AddDefaulted_GetRef().CalculationClass = UBFDamageExecution::StaticClass();
			FGameplayEffectSpec Spec(Effect, Source.MakeEffectContext(), 1.f);
			Spec.SetSetByCallerMagnitude(BFGameplayTags::SetByCaller_AttackMultiplier, Multiplier);
			Source.ApplyGameplayEffectSpecToTarget(Spec, &Target);
		}

		FBFTestWorld World;
		ABFPlayerCharacter* Player = nullptr;
		ABFBossCharacter* Dragon = nullptr;
		UBFCheatSubsystem* Cheats = nullptr;
		UAbilitySystemComponent* PlayerASC = nullptr;
		UAbilitySystemComponent* DragonASC = nullptr;
	};

	const FBFTuningEntry* Find(const TArray<FBFTuningEntry>& Entries, const TCHAR* Asset, const TCHAR* Property)
	{
		return Entries.FindByPredicate([=](const FBFTuningEntry& Entry) { return Entry.GetAssetName() == Asset && Entry.Property == Property; });
	}
}

bool FBFTuningApplyTest::RunTest(const FString& Parameters)
{
	using namespace BFCheatTestData;
	FCheatScene Scene;
	if (!Scene.Start(*this))
	{
		return false;
	}
	UBFTuningSubsystem* Tuning = Scene.World.Get()->GetSubsystem<UBFTuningSubsystem>();
	const TArray<FBFTuningEntry> Entries = Tuning->GetEntries();
	const FBFTuningEntry* Buffer = Find(Entries, TEXT("DA_Combat"), TEXT("InputBufferSeconds"));
	const FBFTuningEntry* Shield = Entries.FindByPredicate([](const FBFTuningEntry& Entry) { return Entry.Object->IsA<UBFShieldDefinition>() && Entry.Property == TEXT("GuardedDamageNegationPhysical"); });
	const FBFTuningEntry* Attack = Find(Entries, TEXT("DA_Dragon_Attack_RightClawSwipe"), TEXT("PlayRate"));
	if (!TestNotNull(TEXT("The walk from the player finds DA_Combat"), Buffer) || !TestNotNull(TEXT("and the shield"), Shield)
		|| !TestNotNull(TEXT("The walk from the dragon finds an attack behind its tree"), Attack))
	{
		return false;
	}
	TestFalse(TEXT("No trial asset is in the catalog"), Entries.ContainsByPredicate([](const FBFTuningEntry& Entry) { return Entry.Asset.Contains(TEXT("/Trial/")); }));

	const float OldBuffer = Scene.Player->GetBFAbilitySystemComponent()->GetInputBufferSeconds();
	Tuning->GetSession().Set(*Buffer, FBFTuningValue(OldBuffer + 0.1));
	Tuning->GetSession().Set(*Shield, FBFTuningValue(0.125));
	Tuning->Tick(0.01f);
	TestEqual(TEXT("The copied input buffer time follows without a retry"), Scene.Player->GetBFAbilitySystemComponent()->GetInputBufferSeconds(), OldBuffer + 0.1f, 1e-4f);
	TestEqual(TEXT("So does the guard's negation"), Scene.PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetGuardedDamageNegationPhysicalAttribute()), 0.125f);
	Tuning->GetSession().RevertAll();
	Tuning->Tick(0.01f);
	TestEqual(TEXT("A revert reaches the copy too"), Scene.Player->GetBFAbilitySystemComponent()->GetInputBufferSeconds(), OldBuffer, 1e-4f);

	const FBFTuningEntry* Weapon = Find(Entries, *FPaths::GetBaseFilename(Scene.Player->WeaponDefinition->GetPackage()->GetName()), TEXT("SweepShape.Radius"));
	if (TestNotNull(TEXT("The weapon's sweep radius is in the catalog"), Weapon))
	{
		TestTrue(TEXT("A new weapon shape goes in between swings"), BFTuningApply::Apply(*Scene.World.Get(), *Weapon));
		Scene.PlayerASC->AddLooseGameplayTag(BFGameplayTags::State_Attack);
		TestFalse(TEXT("and waits for the end of a swing"), BFTuningApply::Apply(*Scene.World.Get(), *Weapon));
		Scene.PlayerASC->RemoveLooseGameplayTag(BFGameplayTags::State_Attack);
	}

	const FBFTuningEntry* SpotWidth = Find(Entries, TEXT("DA_Dragon_ContactShade"), TEXT("Spots[0].HalfWidth"));
	const FBFTuningEntry* SpotOpacity = Find(Entries, TEXT("DA_Dragon_ContactShade"), TEXT("Spots[0].Opacity"));
	const UDecalComponent* Spot = Scene.Dragon->FindComponentByClass<UDecalComponent>();
	if (TestTrue(TEXT("The dragon has a spot under its foot and the spot is in the catalog"), SpotWidth && SpotOpacity && Spot))
	{
		Tuning->GetSession().Set(*SpotWidth, FBFTuningValue(123.0));
		Tuning->GetSession().Set(*SpotOpacity, FBFTuningValue(0.25));
		Tuning->Tick(0.01f);
		float Strength = 0.f;
		Spot->GetDecalMaterial()->GetScalarParameterValue(FName(TEXT("Strength")), Strength);
		TestEqual(TEXT("The spot takes its new width"), Spot->DecalSize.Y, 123.0);
		TestEqual(TEXT("and its new opacity"), Strength, 0.25f);
	}

	const FBFTuningEntry* DragonPower = Find(Entries, TEXT("GE_Dragon_InitAttributes"), TEXT("AttackPower"));
	const FBFTuningEntry* PlayerMax = Find(Entries, TEXT("GE_Player_InitAttributes"), TEXT("MaxHP"));
	if (TestTrue(TEXT("The attributes of the effects are in the catalog"), DragonPower && PlayerMax))
	{
		Tuning->GetSession().Set(*DragonPower, FBFTuningValue(77.0));
		Tuning->GetSession().Set(*PlayerMax, FBFTuningValue(1000.0));
		Tuning->Tick(0.01f);
		TestEqual(TEXT("The dragon's attack power is the new one"), Scene.DragonASC->GetNumericAttribute(UBFCombatAttributeSet::GetAttackPowerAttribute()), 77.f);
		Scene.Player->Respawn();
		TestEqual(TEXT("The new maximum HP stays after a respawn"), Scene.PlayerASC->GetNumericAttribute(MaxHP), 1000.f);
		TestEqual(TEXT("and is filled"), Scene.PlayerASC->GetNumericAttribute(HP), 1000.f);
	}
	return true;
}

// A dial whose asset or property has a new name goes from the panel without a word.
bool FBFTuningNamesTest::RunTest(const FString& Parameters)
{
	using namespace BFCheatTestData;
	FCheatScene Scene;
	if (!Scene.Start(*this))
	{
		return false;
	}
	const TArray<FBFTuningEntry> Entries = Scene.World.Get()->GetSubsystem<UBFTuningSubsystem>()->GetEntries();
	const TArray<TPair<FString, FString>> Dials = BFTuningNames::GetDials();
	TestTrue(TEXT("There are dials"), !Dials.IsEmpty());
	for (const TPair<FString, FString>& Dial : Dials)
	{
		const FBFTuningEntry* Entry = Find(Entries, *Dial.Key, *Dial.Value);
		TestTrue(FString::Printf(TEXT("The dial %s of %s points at a value that can be tuned"), *Dial.Value, *Dial.Key), Entry && Entry->bDial && Entry->CanTune());
	}
	const FBFTuningEntry* Blend = Entries.FindByPredicate([](const FBFTuningEntry& Entry) { return Entry.GetAssetName() == TEXT("DA_PlayerMovement") && Entry.Property.Contains(TEXT("BlendSeconds")); });
	TestTrue(TEXT("A transition time cannot be tuned and says why"), Blend && !Blend->CanTune() && Blend->Timing == EBFTuningTiming::Never && !Blend->Note.IsEmpty());
	return true;
}

// The assets outlive the world of a fight, so a value left in them would go on into the next one.
bool FBFTuningWorldEndTest::RunTest(const FString& Parameters)
{
	using namespace BFCheatTestData;
	TArray<TPair<FBFTuningEntry, FBFTuningValue>> Originals;
	{
		FCheatScene Scene;
		if (!Scene.Start(*this))
		{
			return false;
		}
		UBFTuningSubsystem* Tuning = Scene.World.Get()->GetSubsystem<UBFTuningSubsystem>();
		const TArray<FBFTuningEntry> Entries = Tuning->GetEntries();
		for (const FBFTuningEntry* Entry : { Find(Entries, TEXT("DA_Combat"), TEXT("InputBufferSeconds")), Find(Entries, TEXT("GE_Player_InitAttributes"), TEXT("MaxHP")) })
		{
			FBFTuningValue Original;
			if (!TestTrue(TEXT("A value of an asset and one of an effect are in the catalog"), Entry && Entry->Read(Original)))
			{
				return false;
			}
			Originals.Emplace(*Entry, Original);
			TestTrue(TEXT("and take a new value"), Tuning->GetSession().Set(*Entry, FBFTuningValue(Original.Get() * 2.0)));
		}
	}
	for (const TPair<FBFTuningEntry, FBFTuningValue>& Original : Originals)
	{
		FBFTuningValue Now;
		TestTrue(FString::Printf(TEXT("%s is the original after the world ends"), *Original.Key.Property), Original.Key.Read(Now) && Now == Original.Value);
	}
	return true;
}

bool FBFCheatInvulnerabilityTest::RunTest(const FString& Parameters)
{
	using namespace BFCheatTestData;
	FCheatScene Scene;
	if (!Scene.Start(*this))
	{
		return false;
	}
	int32 Damaged = 0;
	float LastDamage = 0.f;
	const_cast<UBFCombatAttributeSet*>(Scene.PlayerASC->GetSet<UBFCombatAttributeSet>())->OnDamaged.AddLambda([&](const FGameplayEffectContextHandle&, float Damage) { ++Damaged; LastDamage = Damage; });
	const float Full = Scene.PlayerASC->GetNumericAttribute(HP);

	Scene.Cheats->SetInvulnerability(EBFInvulnerability::NoDamage);
	FCheatScene::Hit(*Scene.DragonASC, *Scene.PlayerASC, 1.f);
	TestTrue(TEXT("Without damage the hit still lands, with its full size"), Damaged == 1 && LastDamage > 0.f);
	TestEqual(TEXT("and takes no HP"), Scene.PlayerASC->GetNumericAttribute(HP), Full);
	const float Size = LastDamage;
	FCheatScene::Hit(*Scene.DragonASC, *Scene.PlayerASC, 100.f);
	TestTrue(TEXT("A hit that would kill does not"), Scene.PlayerASC->GetNumericAttribute(HP) == Full && !Scene.PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead));

	Scene.Cheats->SetInvulnerability(EBFInvulnerability::NoHit);
	Damaged = 0;
	TestTrue(TEXT("Without hits the player has the dodge's tag"), Scene.PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_IFrames));
	FCheatScene::Hit(*Scene.DragonASC, *Scene.PlayerASC, 1.f);
	TestTrue(TEXT("and the hit does not land"), Damaged == 0 && Scene.PlayerASC->GetNumericAttribute(HP) == Full);
	Scene.PlayerASC->AddLooseGameplayTag(BFGameplayTags::State_IFrames);
	Scene.PlayerASC->RemoveLooseGameplayTag(BFGameplayTags::State_IFrames);
	TestTrue(TEXT("The end of a dodge leaves it on"), Scene.PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_IFrames));

	Scene.Cheats->SetInvulnerability(EBFInvulnerability::Off);
	TestFalse(TEXT("Off takes the tag away"), Scene.PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_IFrames));
	FCheatScene::Hit(*Scene.DragonASC, *Scene.PlayerASC, 1.f);
	TestEqual(TEXT("and a hit takes HP again"), Scene.PlayerASC->GetNumericAttribute(HP), Full - Size, 0.1f);

	Scene.Cheats->SetFlaskUnlimited(true);
	const float Charges = Scene.PlayerASC->GetNumericAttribute(Flask);
	Scene.PlayerASC->ApplyModToAttribute(Flask, EGameplayModOp::AddBase, -1.f);
	TestEqual(TEXT("An unlimited flask keeps its charges"), Scene.PlayerASC->GetNumericAttribute(Flask), Charges);
	Scene.Cheats->SetFlaskUnlimited(false);
	Scene.PlayerASC->ApplyModToAttribute(Flask, EGameplayModOp::AddBase, -1.f);
	TestEqual(TEXT("Off spends them again"), Scene.PlayerASC->GetNumericAttribute(Flask), Charges - 1.f);

	Scene.Cheats->SetBossUndying(true);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		FCheatScene::Hit(*Scene.PlayerASC, *Scene.DragonASC, 1000.f);
		TestEqual(TEXT("A killing blow leaves an undying dragon 1 HP"), Scene.DragonASC->GetNumericAttribute(HP), 1.f);
		TestFalse(TEXT("and no death"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
	}
	Scene.Cheats->SetBossUndying(false);
	FCheatScene::Hit(*Scene.PlayerASC, *Scene.DragonASC, 1000.f);
	TestTrue(TEXT("Off lets it die"), Scene.DragonASC->GetNumericAttribute(HP) == 0.f && Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
	return true;
}

bool FBFCheatRetryTest::RunTest(const FString& Parameters)
{
	using namespace BFCheatTestData;
	FString WaiveAtStart;
	IConsoleVariable* Waive = IConsoleManager::Get().FindConsoleVariable(UBFCheatSubsystem::WaiveStaminaCost);
	WaiveAtStart = Waive->GetString();
	{
		FCheatScene Scene;
		if (!Scene.Start(*this))
		{
			return false;
		}
		Scene.Cheats->SetInvulnerability(EBFInvulnerability::NoHit);
		Scene.Cheats->SetStaminaUnlimited(true);
		Scene.Cheats->SetFlaskUnlimited(true);
		Scene.Cheats->SetBossUndying(true);
		Scene.Cheats->SetGameSpeed(0.5f);
		const TArray<FString> Before = Scene.Cheats->GetActiveNames();
		TestEqual(TEXT("Every cheat that is on has a name"), Before.Num(), 5);

		Scene.Cheats->KillPlayer();
		TestEqual(TEXT("The kill passes the invulnerability"), Scene.PlayerASC->GetNumericAttribute(HP), 0.f);
		// No player controls the pawn of this world, so the retry does not find it by itself.
		Scene.Player->Respawn();
		Scene.Cheats->BackToStart();
		Scene.Cheats->Tick(0.01f);
		TestTrue(TEXT("The retry fills the player"), Scene.PlayerASC->GetNumericAttribute(HP) > 0.f);
		TestEqual(TEXT("The cheats are still on"), Scene.Cheats->GetActiveNames(), Before);
		TestTrue(TEXT("The dodge's tag too"), Scene.PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_IFrames));
		Scene.Cheats->SetBossHP(5.f);
		FCheatScene::Hit(*Scene.PlayerASC, *Scene.DragonASC, 1000.f);
		TestEqual(TEXT("and the dragon still does not die"), Scene.DragonASC->GetNumericAttribute(HP), 1.f);
	}
	TestEqual(TEXT("The end of the world turns the console variable back"), Waive->GetString(), WaiveAtStart);
	return true;
}

#endif
