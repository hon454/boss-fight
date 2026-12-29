#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayCueNotify_Looping.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFFloorMarkRules.h"
#include "Boss/BFFloorMarkSettings.h"
#include "Boss/BFFloorMarkSubsystem.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Tests/BFTestLoopingCue.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFloorMarkRulesTest, "BossFight.Boss.FloorMarkRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFloorMarkLimitTest, "BossFight.Dragon.FloorMarks.OldestFadesAndRetryClears",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFloorMarkOutlastTest, "BossFight.Dragon.FloorMarks.OutlastTheDragon",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFloorMarkAttackTest, "BossFight.Dragon.FloorMarks.AttacksLeaveMarks",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFFloorMarkFireTest, "BossFight.Dragon.FloorMarks.FireLeavesSoot",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFFloorMarkTestData
{
	const TCHAR* const SettingsPath = TEXT("/Game/_BossFight/Dragon/FX/DA_Dragon_FloorMarks.DA_Dragon_FloorMarks");
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_{0}.DA_Dragon_Attack_{0}");
	const TCHAR* const CuePath = TEXT("/Game/_BossFight/Dragon/Cues/GC_Dragon_{0}.GC_Dragon_{0}_C");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float LongestAttack = 12.f;
	// The dragon's origin floats a little over the floor.
	constexpr float FloorTolerance = 5.f;

	void Tick(FBFTestWorld& World, float Seconds)
	{
		for (float Elapsed = 0.f; Elapsed < Seconds; Elapsed += TickSeconds)
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
		}
	}

	ABFBossCharacter* SpawnDragon(FBFTestWorld& World)
	{
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ABFBossCharacter* Dragon = DragonClass ? World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params) : nullptr;
		return Dragon && World.StandOnFloor(*Dragon) ? Dragon : nullptr;
	}
}

bool FBFFloorMarkRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFFloorMarkRules;

	const TOptional<FFloatInterval> Down = FindTouchedFloor(100.f, 45.f, 10.f, 1000.f);
	if (TestTrue(TEXT("A fire that looks down touches the floor"), Down.IsSet()))
	{
		TestNearlyEqual(TEXT("from its lower edge"), Down->Min, 100.f / FMath::Tan(FMath::DegreesToRadians(55.f)), 0.01f);
		TestNearlyEqual(TEXT("to its upper edge"), Down->Max, 100.f / FMath::Tan(FMath::DegreesToRadians(35.f)), 0.01f);
	}
	const TOptional<FFloatInterval> Level = FindTouchedFloor(100.f, 0.f, 10.f, 1000.f);
	TestTrue(TEXT("A level fire touches the floor from its lower edge to its reach"), Level.IsSet() && FMath::IsNearlyEqual(Level->Min, 567.13f, 0.1f) && Level->Max == 1000.f);
	const TOptional<FFloatInterval> Straight = FindTouchedFloor(100.f, 85.f, 10.f, 1000.f);
	TestTrue(TEXT("A fire straight down touches the floor from under its tip"), Straight.IsSet() && Straight->Min == 0.f);
	TestFalse(TEXT("A fire that looks up does not touch the floor"), FindTouchedFloor(100.f, -20.f, 10.f, 1000.f).IsSet());
	TestFalse(TEXT("A fire that comes down past its reach does not touch the floor"), FindTouchedFloor(300.f, 0.f, 10.f, 1000.f).IsSet());
	TestFalse(TEXT("A fire under the floor does not touch it"), FindTouchedFloor(-1.f, 45.f, 10.f, 1000.f).IsSet());

	TestEqual(TEXT("A short touch has one mark"), PlaceAlong(FFloatInterval(100.f, 150.f), 200.f, 500.f), TArray<float>({ 300.f }));
	TestEqual(TEXT("A long touch has marks as far as they fit"), PlaceAlong(FFloatInterval(100.f, 1600.f), 200.f, 500.f), TArray<float>({ 300.f, 800.f, 1300.f }));

	TestTrue(TEXT("A cue at the greatest height leaves a spot"), LeavesSpot(400.0, 400.0));
	TestFalse(TEXT("A cue above the greatest height leaves a spot"), LeavesSpot(400.1, 400.0));

	// 300 cm/s for 0.1 s is 30 cm.
	TestFalse(TEXT("A paw at the still speed on the floor has stopped"), HasSlideEnded(0.0, 30.0, 30.0, 300.0, 0.1));
	TestTrue(TEXT("A paw below the still speed has stopped"), HasSlideEnded(0.0, 30.0, 29.9, 300.0, 0.1));
	TestFalse(TEXT("A paw at the lift height has left the floor"), HasSlideEnded(30.0, 30.0, 100.0, 300.0, 0.1));
	TestTrue(TEXT("A paw above the lift height has left the floor"), HasSlideEnded(30.1, 30.0, 100.0, 300.0, 0.1));
	TestTrue(TEXT("A paw at the lift height is on the floor"), IsPawOnFloor(30.0, 30.0));
	TestFalse(TEXT("A paw above the lift height is on the floor"), IsPawOnFloor(30.1, 30.0));

	const auto HalfLength = [](double Way) { return FindSlideHalfLength(Way, 120.f, 170.f, 420.f); };
	TestFalse(TEXT("A way under the least one leaves a mark"), HalfLength(119.9).IsSet());
	TestEqual(TEXT("The half length of the least way"), HalfLength(120.0).Get(0.f), 170.f);
	TestEqual(TEXT("The half length of a way between the limits"), HalfLength(600.0).Get(0.f), 300.f);
	TestEqual(TEXT("The half length of a long way"), HalfLength(2000.0).Get(0.f), 420.f);
	TestEqual(TEXT("The half length when the greatest is under the least"), FindSlideHalfLength(600.0, 120.f, 170.f, 100.f).Get(0.f), 170.f);

	const FVector2D Taken[] = { FVector2D(0.0, 0.0) };
	TestFalse(TEXT("A place near a mark is taken"), IsFree(Taken, FVector2D(300.0, 300.0), 500.f));
	TestTrue(TEXT("A place at the spacing is free"), IsFree(Taken, FVector2D(300.0, 400.0), 500.f));
	return true;
}

bool FBFFloorMarkLimitTest::RunTest(const FString& Parameters)
{
	using namespace BFFloorMarkTestData;

	const UBFFloorMarkSettings* Settings = LoadObject<UBFFloorMarkSettings>(nullptr, SettingsPath);
	FBFTestWorld World;
	UBFFloorMarkSubsystem* Subsystem = World.Get()->GetSubsystem<UBFFloorMarkSubsystem>();
	UBFFightFlowSubsystem* Flow = World.Get()->GetSubsystem<UBFFightFlowSubsystem>();
	if (!TestNotNull(TEXT("The settings load"), Settings) || !TestNotNull(TEXT("The world holds marks"), Subsystem) || !TestNotNull(TEXT("The world has a flow"), Flow)
		|| !TestTrue(TEXT("The settings have a spot"), Settings->Spots.Num() > 0))
	{
		return false;
	}

	constexpr int32 Extra = 5;
	TArray<TWeakObjectPtr<UDecalComponent>> Made;
	for (int32 Index = 0; Index < Settings->MaxMarks + Extra; ++Index)
	{
		Subsystem->AddMark(*Settings, Settings->Spots[0].Shape, FVector(100.0 * Index, 0.0, 0.0), 0.f);
		Made.Add(Subsystem->GetMarks().Last().Get());
		Tick(World, TickSeconds);
	}
	TestEqual(TEXT("The marks that stay"), Subsystem->GetMarks().Num(), Settings->MaxMarks);
	TestEqual(TEXT("The marks that fade"), Subsystem->GetFadingMarks().Num(), Extra);
	for (int32 Index = 0; Index < Made.Num(); ++Index)
	{
		const bool bOld = Index < Extra;
		TestEqual(FString::Printf(TEXT("The mark %d fades"), Index), Subsystem->GetFadingMarks().Contains(Made[Index].Get()), bOld);
		TestEqual(FString::Printf(TEXT("The mark %d stays"), Index), Subsystem->GetMarks().Contains(Made[Index].Get()), !bOld);
		TestEqual(FString::Printf(TEXT("The seconds in which the mark %d fades"), Index), Made[Index]->GetFadeDuration(), bOld ? Settings->FadeOutSeconds : 0.f);
	}
	Tick(World, Settings->FadeOutSeconds + 0.5f);
	for (int32 Index = 0; Index < Made.Num(); ++Index)
	{
		TestEqual(FString::Printf(TEXT("The mark %d is there after the fade"), Index), Made[Index].IsValid(), Index >= Extra);
	}

	// One more, so that a mark fades as the retry comes.
	Subsystem->AddMark(*Settings, Settings->Spots[0].Shape, FVector::ZeroVector, 0.f);
	Made.Add(Subsystem->GetMarks().Last().Get());
	Flow->StartRetry();
	TestEqual(TEXT("The marks after a retry"), Subsystem->GetMarks().Num(), 0);
	TestEqual(TEXT("The fading marks after a retry"), Subsystem->GetFadingMarks().Num(), 0);
	TestFalse(TEXT("A mark is left after a retry"), Made.ContainsByPredicate([](const TWeakObjectPtr<UDecalComponent>& Mark) { return Mark.IsValid(); }));
	return true;
}

bool FBFFloorMarkOutlastTest::RunTest(const FString& Parameters)
{
	using namespace BFFloorMarkTestData;

	const UBFFloorMarkSettings* Settings = LoadObject<UBFFloorMarkSettings>(nullptr, SettingsPath);
	FBFTestWorld World;
	const UBFFloorMarkSubsystem* Subsystem = World.Get()->GetSubsystem<UBFFloorMarkSubsystem>();
	ABFBossCharacter* Dragon = SpawnDragon(World);
	if (!TestNotNull(TEXT("The settings load"), Settings) || !TestNotNull(TEXT("The world holds marks"), Subsystem) || !TestNotNull(TEXT("The dragon stands on a floor"), Dragon))
	{
		return false;
	}
	const double Floor = Dragon->GetMesh()->GetComponentLocation().Z;
	FGameplayCueParameters Cue;
	Cue.Location = FVector(1000.0, 0.0, Floor);
	Dragon->GetAbilitySystemComponent()->ExecuteGameplayCue(BFGameplayTags::GameplayCue_Dragon_ClawSlam, Cue);
	// A fireball bursts at the height of its middle, near the floor or in the air.
	Cue.Location = FVector(-1000.0, 0.0, Floor + 0.5 * Settings->MaxHeightOfSpot);
	Dragon->GetAbilitySystemComponent()->ExecuteGameplayCue(BFGameplayTags::GameplayCue_Dragon_FireballExplosion, Cue);
	Cue.Location = FVector(-1000.0, 1000.0, Floor + Settings->MaxHeightOfSpot + 50.0);
	Dragon->GetAbilitySystemComponent()->ExecuteGameplayCue(BFGameplayTags::GameplayCue_Dragon_FireballExplosion, Cue);
	Tick(World, 0.1f);
	if (!TestEqual(TEXT("The marks of a slam and of the burst on the floor"), Subsystem->GetMarks().Num(), 2))
	{
		return false;
	}
	TestEqual(TEXT("The crack is where the slam was"), Subsystem->GetMarks()[0]->GetComponentLocation(), FVector(1000.0, 0.0, Floor), FloorTolerance);
	TestEqual(TEXT("The soot is under the burst"), Subsystem->GetMarks()[1]->GetComponentLocation(), FVector(-1000.0, 0.0, Floor), FloorTolerance);
	TestTrue(TEXT("The mark looks down"), Subsystem->GetMarks()[0]->GetForwardVector().Equals(FVector::DownVector, 0.001));

	Dragon->Destroy();
	Tick(World, 1.f);
	TestEqual(TEXT("The marks after the dragon is gone"), Subsystem->GetMarks().Num(), 2);
	for (const UDecalComponent* Mark : Subsystem->GetMarks())
	{
		TestTrue(TEXT("A mark is in the world after the dragon is gone"), IsValid(Mark) && Mark->IsRegistered());
	}
	return true;
}

bool FBFFloorMarkAttackTest::RunTest(const FString& Parameters)
{
	using namespace BFFloorMarkTestData;

	struct FAttack
	{
		const TCHAR* Name;
		const TCHAR* Material;
		int32 Least;
		int32 Most;
	};
	const FAttack Attacks[] = { { TEXT("RightClawSlam"), TEXT("Crack"), 1, 1 }, { TEXT("LeftClawSlam"), TEXT("Crack"), 1, 1 }, { TEXT("DiveSlam"), TEXT("Crack"), 1, 1 },
		{ TEXT("RearingFireballs"), TEXT("Crack"), 2, 2 }, { TEXT("RightClawSwipe"), TEXT("Claw"), 1, 1 }, { TEXT("RightClawAndBiteCombo"), TEXT("Claw"), 1, 1 },
		{ TEXT("TailSwipeDouble"), nullptr, 0, 0 } };
	for (const FAttack& Attack : Attacks)
	{
		FBFTestWorld World;
		const UBFFloorMarkSubsystem* Subsystem = World.Get()->GetSubsystem<UBFFloorMarkSubsystem>();
		ABFBossCharacter* Dragon = SpawnDragon(World);
		ABFTrainingDummy* Target = World.Spawn<ABFTrainingDummy>();
		const UBFBossAttackDefinition* Definition = LoadObject<UBFBossAttackDefinition>(nullptr, *FString::Format(AttackPath, { Attack.Name }));
		if (!TestNotNull(TEXT("The dragon stands on a floor"), Dragon) || !TestNotNull(TEXT("The target spawns"), Target) || !TestNotNull(FString(Attack.Name) + TEXT(" loads"), Definition))
		{
			return false;
		}
		Dragon->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Target->GetCharacterMovement()->GravityScale = 0.f;
		Target->SetActorLocation(FVector(2500.0, 0.0, 0.0));
		if (!TestTrue(FString(Attack.Name) + TEXT(" starts"), Dragon->GetCombat()->StartAttack(Target, Definition)))
		{
			continue;
		}
		Tick(World, LongestAttack);
		int32 Count = 0;
		FString Seen;
		for (const UDecalComponent* Mark : Subsystem->GetMarks())
		{
			const FString Material = GetNameSafe(Mark->GetDecalMaterial());
			Count += Attack.Material && Material.EndsWith(Attack.Material) ? 1 : 0;
			Seen += Material + TEXT(" ") + Mark->GetComponentLocation().ToCompactString() + TEXT("; ");
			TestNearlyEqual(FString(Attack.Name) + TEXT(": the mark is on the floor"), Mark->GetComponentLocation().Z, Dragon->GetMesh()->GetComponentLocation().Z, 20.0);
		}
		TestTrue(FString::Printf(TEXT("%s leaves %d to %d marks of its kind and has %d of %d: %s"), Attack.Name, Attack.Least, Attack.Most, Count, Subsystem->GetMarks().Num(), *Seen),
			Count >= Attack.Least && Count <= Attack.Most && (Attack.Material || Subsystem->GetMarks().IsEmpty()));
		AddInfo(FString::Printf(TEXT("%s: %d marks: %s"), Attack.Name, Subsystem->GetMarks().Num(), *Seen));
	}
	return true;
}

// The tests draw nothing, so a cue makes no flame here and the test gives it one.
bool FBFFloorMarkFireTest::RunTest(const FString& Parameters)
{
	using namespace BFFloorMarkTestData;

	const UBFFloorMarkSettings* Settings = LoadObject<UBFFloorMarkSettings>(nullptr, SettingsPath);
	FBFTestWorld World;
	UBFFloorMarkSubsystem* Subsystem = World.Get()->GetSubsystem<UBFFloorMarkSubsystem>();
	ABFBossCharacter* Dragon = SpawnDragon(World);
	if (!TestNotNull(TEXT("The settings load"), Settings) || !TestNotNull(TEXT("The dragon stands on a floor"), Dragon))
	{
		return false;
	}
	for (const TCHAR* Name : { TEXT("Breath"), TEXT("FlameSweep"), TEXT("BackJumpBreath"), TEXT("RushCombo") })
	{
		const UClass* CueClass = LoadClass<ABFGameplayCueNotify_Looping>(nullptr, *FString::Format(CuePath, { Name }));
		const ABFGameplayCueNotify_Looping* Cue = CueClass ? GetDefault<ABFGameplayCueNotify_Looping>(CueClass) : nullptr;
		TestTrue(FString(Name) + TEXT(": the cue has the marks and they have its fire"), Cue && Cue->FloorMarks == Settings
			&& Settings->Streams.ContainsByPredicate([Cue](const FBFFloorMarkStream& Row) { return Row.Cue == Cue->GameplayCueTag; }));
	}

	const FBFFloorMarkStream* Row = Settings->Streams.FindByPredicate([](const FBFFloorMarkStream& Stream) { return Stream.Cue == BFGameplayTags::GameplayCue_Dragon_Breath; });
	if (!TestNotNull(TEXT("The breath leaves marks"), Row))
	{
		return false;
	}
	const double Floor = Dragon->GetMesh()->GetComponentLocation().Z;
	UBFTestFXComponent* Flame = NewObject<UBFTestFXComponent>(Dragon);
	Flame->SetWorldLocation(FVector(500.0, 0.0, Floor + 300.0));
	const auto Aim = [Flame, &World](float Pitch, float Yaw)
	{
		Flame->SetWorldRotation(FRotator(Pitch, Yaw, 0.f));
		Tick(World, 0.1f);
	};
	ABFTestLoopingCue* Fire = World.Spawn<ABFTestLoopingCue>();
	if (!TestNotNull(TEXT("The cue spawns"), Fire))
	{
		return false;
	}
	Fire->GameplayCueTag = Row->Cue;
	Fire->FloorMarks = Settings;
	Fire->GetParticles().Add(Flame);
	Fire->Begin(*Dragon);
	Aim(30.f, 0.f);
	TestEqual(TEXT("The marks of a fire that looks up"), Subsystem->GetMarks().Num(), 0);
	Aim(-27.f, 0.f);
	const int32 First = Subsystem->GetMarks().Num();
	TestTrue(TEXT("A fire that looks down leaves a mark"), First > 0);
	Aim(-27.f, 0.f);
	TestEqual(TEXT("The marks of a fire that stands still"), Subsystem->GetMarks().Num(), First);
	Aim(-27.f, 90.f);
	TestTrue(TEXT("A fire that turns leaves more"), Subsystem->GetMarks().Num() > First);
	const TConstArrayView<TObjectPtr<UDecalComponent>> Marks = Subsystem->GetMarks();
	for (int32 Index = 0; Index < Marks.Num(); ++Index)
	{
		TestNearlyEqual(TEXT("The soot is on the floor"), Marks[Index]->GetComponentLocation().Z, Floor, static_cast<double>(FloorTolerance));
		for (int32 Other = 0; Other < Index; ++Other)
		{
			TestTrue(TEXT("Two marks of one fire are apart"), FVector::Dist2D(Marks[Index]->GetComponentLocation(), Marks[Other]->GetComponentLocation()) >= Row->Spacing - 1.0);
		}
	}
	const int32 Last = Marks.Num();
	Fire->End(*Dragon);
	Aim(-27.f, 180.f);
	TestEqual(TEXT("The marks after the fire is out"), Subsystem->GetMarks().Num(), Last);
	return true;
}

#endif
