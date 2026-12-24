#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFDamageExecution.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "BFCheatSubsystem.h"
#include "BFTuningApply.h"
#include "BFTuningSession.h"
#include "BFTuningSubsystem.h"
#include "BossFightTuning.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFCombatSettings.h"
#include "Combat/BFShieldDefinition.h"
#include "Combat/BFWeaponDefinition.h"
#include "Engine/Engine.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "Kismet/GameplayStatics.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningApplyTest, "BossFight.Tuning.ApplyAgain", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningMaximumTest, "BossFight.Tuning.MaximumKeepsTheShare", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTuningWorldEndTest, "BossFight.Tuning.WorldEndPutsBack", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCheatInvulnerabilityTest, "BossFight.Tuning.Cheats.Invulnerability", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCheatUndyingTest, "BossFight.Tuning.Cheats.BossUndying", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCheatVitalsTest, "BossFight.Tuning.Cheats.SetAndFillVitals", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCheatRetryTest, "BossFight.Tuning.Cheats.StayAfterRetry", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFCheatConsoleTest, "BossFight.Tuning.Cheats.Console", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFCheatTestData
{
	const FGameplayAttribute HP = UBFCombatAttributeSet::GetHPAttribute();
	const FGameplayAttribute MaxHP = UBFCombatAttributeSet::GetMaxHPAttribute();
	const FGameplayAttribute Stamina = UBFPlayerAttributeSet::GetStaminaAttribute();
	const FGameplayAttribute MaxStamina = UBFPlayerAttributeSet::GetMaxStaminaAttribute();
	const FGameplayAttribute Flask = UBFPlayerAttributeSet::GetFlaskChargesAttribute();
	const FGameplayAttribute MaxFlask = UBFPlayerAttributeSet::GetMaxFlaskChargesAttribute();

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
	return true;
}

bool FBFTuningMaximumTest::RunTest(const FString& Parameters)
{
	using namespace BFCheatTestData;
	FCheatScene Scene;
	if (!Scene.Start(*this))
	{
		return false;
	}
	UBFTuningSubsystem* Tuning = Scene.World.Get()->GetSubsystem<UBFTuningSubsystem>();
	const TArray<FBFTuningEntry> Entries = Tuning->GetEntries();
	const FBFTuningEntry* PlayerMax = Find(Entries, TEXT("GE_Player_InitAttributes"), TEXT("MaxHP"));
	const FBFTuningEntry* StaminaMax = Find(Entries, TEXT("GE_Player_InitAttributes"), TEXT("MaxStamina"));
	const FBFTuningEntry* DragonPower = Find(Entries, TEXT("GE_Dragon_InitAttributes"), TEXT("AttackPower"));
	if (!TestTrue(TEXT("The three attributes are in the catalog"), PlayerMax && StaminaMax && DragonPower))
	{
		return false;
	}
	const auto Set = [Tuning](const FBFTuningEntry& Entry, double Value)
	{
		Tuning->GetSession().Set(Entry, FBFTuningValue(Value));
		Tuning->Tick(0.01f);
	};
	Scene.PlayerASC->SetNumericAttributeBase(HP, Scene.PlayerASC->GetNumericAttribute(MaxHP) * 0.5f);
	Scene.PlayerASC->SetNumericAttributeBase(Stamina, Scene.PlayerASC->GetNumericAttribute(MaxStamina) * 0.25f);
	Set(*PlayerMax, 1000.0);
	Set(*StaminaMax, 200.0);
	TestTrue(TEXT("A higher maximum HP keeps the half"), Scene.PlayerASC->GetNumericAttribute(MaxHP) == 1000.f && FMath::IsNearlyEqual(Scene.PlayerASC->GetNumericAttribute(HP), 500.f, 0.1f));
	TestTrue(TEXT("and maximum Stamina the quarter"), Scene.PlayerASC->GetNumericAttribute(MaxStamina) == 200.f && FMath::IsNearlyEqual(Scene.PlayerASC->GetNumericAttribute(Stamina), 50.f, 0.1f));
	Set(*PlayerMax, 100.0);
	TestEqual(TEXT("A lower one keeps it too"), Scene.PlayerASC->GetNumericAttribute(HP), 50.f, 0.1f);
	const float DragonHP = Scene.DragonASC->GetNumericAttribute(MaxHP);
	TestTrue(TEXT("The player's value leaves the dragon alone"), DragonHP != 100.f);
	Set(*DragonPower, 77.0);
	TestEqual(TEXT("The dragon's attack power is the new one"), Scene.DragonASC->GetNumericAttribute(UBFCombatAttributeSet::GetAttackPowerAttribute()), 77.f);

	Scene.Player->Respawn();
	TestTrue(TEXT("The new maximum stays after a respawn, filled"), Scene.PlayerASC->GetNumericAttribute(MaxHP) == 100.f && Scene.PlayerASC->GetNumericAttribute(HP) == 100.f);

	Scene.Cheats->KillPlayer();
	Set(*PlayerMax, 2000.0);
	TestEqual(TEXT("A new maximum does not bring a dead player back"), Scene.PlayerASC->GetNumericAttribute(HP), 0.f);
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
	return true;
}

bool FBFCheatUndyingTest::RunTest(const FString& Parameters)
{
	using namespace BFCheatTestData;
	FCheatScene Scene;
	if (!Scene.Start(*this))
	{
		return false;
	}
	Scene.Cheats->SetBossUndying(true);
	TestTrue(TEXT("The dragon's HP is set"), Scene.Cheats->SetBossHP(50.f) && Scene.DragonASC->GetNumericAttribute(HP) == 50.f);
	for (int32 Index = 0; Index < 2; ++Index)
	{
		FCheatScene::Hit(*Scene.PlayerASC, *Scene.DragonASC, 1000.f);
		TestEqual(TEXT("A killing blow leaves 1 HP"), Scene.DragonASC->GetNumericAttribute(HP), 1.f);
		TestFalse(TEXT("and no death"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
	}
	Scene.Cheats->SetBossUndying(false);
	FCheatScene::Hit(*Scene.PlayerASC, *Scene.DragonASC, 1000.f);
	TestTrue(TEXT("Off lets it die"), Scene.DragonASC->GetNumericAttribute(HP) == 0.f && Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
	TestFalse(TEXT("A dead dragon takes no HP from the cheat"), Scene.Cheats->SetBossHP(100.f) || Scene.Cheats->FillBoss());
	return true;
}

bool FBFCheatVitalsTest::RunTest(const FString& Parameters)
{
	using namespace BFCheatTestData;
	FCheatScene Scene;
	if (!Scene.Start(*this))
	{
		return false;
	}
	const UAbilitySystemComponent& Player = *Scene.PlayerASC;
	Scene.Cheats->SetPlayerHP(100.f);
	TestEqual(TEXT("HP is set"), Player.GetNumericAttribute(HP), 100.f);
	Scene.Cheats->SetPlayerHP(0.f);
	TestEqual(TEXT("not to 0"), Player.GetNumericAttribute(HP), 1.f);
	Scene.Cheats->SetPlayerHP(1e6f);
	TestEqual(TEXT("nor past the maximum"), Player.GetNumericAttribute(HP), Player.GetNumericAttribute(MaxHP));
	Scene.Cheats->SetPlayerStamina(0.f);
	TestEqual(TEXT("Stamina goes down to 0"), Player.GetNumericAttribute(Stamina), 0.f);

	Scene.Cheats->SetFlaskUnlimited(true);
	const float Charges = Player.GetNumericAttribute(Flask);
	Scene.PlayerASC->ApplyModToAttribute(Flask, EGameplayModOp::AddBase, -1.f);
	TestEqual(TEXT("An unlimited flask keeps its charges"), Player.GetNumericAttribute(Flask), Charges);
	Scene.Cheats->SetFlaskUnlimited(false);
	Scene.PlayerASC->ApplyModToAttribute(Flask, EGameplayModOp::AddBase, -1.f);
	TestEqual(TEXT("Off spends them again"), Player.GetNumericAttribute(Flask), Charges - 1.f);

	Scene.Cheats->SetPlayerHP(10.f);
	TestTrue(TEXT("The player is filled"), Scene.Cheats->FillPlayer() && Player.GetNumericAttribute(HP) == Player.GetNumericAttribute(MaxHP)
		&& Player.GetNumericAttribute(Stamina) == Player.GetNumericAttribute(MaxStamina) && Player.GetNumericAttribute(Flask) == Player.GetNumericAttribute(MaxFlask));
	Scene.Cheats->SetBossHP(10.f);
	TestTrue(TEXT("The dragon is filled"), Scene.Cheats->FillBoss() && Scene.DragonASC->GetNumericAttribute(HP) == Scene.DragonASC->GetNumericAttribute(MaxHP));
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

bool FBFCheatConsoleTest::RunTest(const FString& Parameters)
{
	using namespace BFCheatTestData;
	FCheatScene Scene;
	if (!Scene.Start(*this))
	{
		return false;
	}
	const auto Run = [&Scene](const TCHAR* Command) { GEngine->Exec(Scene.World.Get(), Command); };
	Run(TEXT("bf.Cheat.PlayerHP 123"));
	Run(TEXT("bf.Cheat.PlayerStamina 12"));
	Run(TEXT("bf.Cheat.BossHP 321"));
	TestTrue(TEXT("The console sets the vitals"), Scene.PlayerASC->GetNumericAttribute(HP) == 123.f && Scene.PlayerASC->GetNumericAttribute(Stamina) == 12.f
		&& Scene.DragonASC->GetNumericAttribute(HP) == 321.f);
	Run(TEXT("bf.Cheat.Invulnerable nodamage"));
	Run(TEXT("bf.Cheat.UnlimitedFlask on"));
	Run(TEXT("bf.Cheat.BossUndying on"));
	Run(TEXT("bf.Cheat.GameSpeed 0.25"));
	TestTrue(TEXT("The console turns the panel's cheats on"), Scene.Cheats->GetInvulnerability() == EBFInvulnerability::NoDamage && Scene.Cheats->IsFlaskUnlimited() && Scene.Cheats->IsBossUndying()
		&& Scene.Cheats->GetGameSpeed() == 0.25f && UGameplayStatics::GetGlobalTimeDilation(Scene.World.Get()) == 0.25f);
	Run(TEXT("bf.Cheat.RepeatAttack RightClawSwipe"));
	const UBFBossAttackDefinition* Repeated = Scene.Cheats->GetRepeatedAttack();
	TestNotNull(TEXT("The console repeats an attack"), Repeated);
	AddExpectedMessagePlain(TEXT("BFCheat bf.Cheat.RepeatAttack did nothing"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	Run(TEXT("bf.Cheat.RepeatAttack NoSuchAttack"));
	TestEqual(TEXT("A name that is not there changes nothing"), Scene.Cheats->GetRepeatedAttack(), Repeated);
	Run(TEXT("bf.Cheat.RepeatAttack off"));
	TestNull(TEXT("Off ends it"), Scene.Cheats->GetRepeatedAttack());

	TestEqual(TEXT("A command from outside a game finds the running one"), UBFTuningSubsystem::FindGameWorld(nullptr), Scene.World.Get());
	TestEqual(TEXT("A command from a game's world stays in it"), UBFTuningSubsystem::FindGameWorld(Scene.World.Get()), Scene.World.Get());
	Run(TEXT("bf.Cheat.FillPlayer"));
	Run(TEXT("bf.Cheat.FillBoss"));
	TestTrue(TEXT("The console fills"), Scene.PlayerASC->GetNumericAttribute(HP) == Scene.PlayerASC->GetNumericAttribute(MaxHP) && Scene.DragonASC->GetNumericAttribute(HP) == Scene.DragonASC->GetNumericAttribute(MaxHP));
	Run(TEXT("bf.Cheat.KillBoss"));
	Run(TEXT("bf.Cheat.KillPlayer"));
	TestTrue(TEXT("The console kills"), Scene.PlayerASC->GetNumericAttribute(HP) == 0.f && Scene.DragonASC->GetNumericAttribute(HP) == 0.f);
	return true;
}

#endif
