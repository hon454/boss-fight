#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossClawTrailComponent.h"
#include "Boss/BFBossClawTrailRules.h"
#include "Boss/BFBossCombatComponent.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Combat/BFHitSweepComponent.h"
#include "Combat/BFSwordTrailRules.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/DataValidation.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossClawTrailWindowTest, "BossFight.Boss.ClawTrail.Rules.OnlyTheStrikingPawInItsWindow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossClawTrailEdgeTest, "BossFight.Boss.ClawTrail.Rules.EveryClawHasASheet",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossClawTrailSpeedTest, "BossFight.Boss.ClawTrail.Rules.TheSlowestClawDecides",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossClawTrailChangeTest, "BossFight.Boss.ClawTrail.Rules.HitStopHoldsTheTrail",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossClawTrailStepTest, "BossFight.Boss.ClawTrail.Rules.StepsStayWithinTheDistance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonClawTrailSettingsTest, "BossFight.Dragon.ClawTrail.Settings",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonClawTrailEndTest, "BossFight.Dragon.ClawTrail.EndsWithTheAttack",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonClawTrailWidthTest, "BossFight.Dragon.ClawTrail.SurvivesAWidthChange",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonClawTrailSlamTest, "BossFight.Dragon.ClawTrail.SlamsDrawOnTheWayDown",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFBossClawTrailTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_LeftClawSwipe.DA_Dragon_Attack_LeftClawSwipe");
	const TCHAR* const SlamPaths[] = { TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_LeftClawSlam.DA_Dragon_Attack_LeftClawSlam"),
		TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_RightClawSlam.DA_Dragon_Attack_RightClawSlam") };
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr int32 MaxFrames = 180;

	FBFBoneSweepShape ShapeOn(FName Bone)
	{
		FBFBoneSweepShape Shape;
		Shape.Bone = Bone;
		return Shape;
	}

	const UBFBossClawTrailSettings* LoadSettings()
	{
		const UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		const ABFBossCharacter* Defaults = DragonClass ? GetDefault<ABFBossCharacter>(DragonClass) : nullptr;
		const UBFBossClawTrailComponent* Trail = Defaults ? Defaults->FindComponentByClass<UBFBossClawTrailComponent>() : nullptr;
		return Trail ? Trail->Settings.Get() : nullptr;
	}

	// Whether a drawn sheet turns more than 45 degrees from one edge to the next. The claws turn at most half of that in a frame.
	bool IsJagged(UBFBossClawTrailComponent& Trail)
	{
		for (int32 Section = 0; Section < Trail.GetNumSections(); ++Section)
		{
			const TArray<FProcMeshVertex>& Vertices = Trail.GetProcMeshSection(Section)->ProcVertexBuffer;
			for (int32 Index = 4; Index < Vertices.Num(); ++Index)
			{
				const FVector Way = (Vertices[Index].Position - Vertices[Index - 2].Position).GetSafeNormal();
				if ((Way | (Vertices[Index - 2].Position - Vertices[Index - 4].Position).GetSafeNormal()) < UE_INV_SQRT_2)
				{
					return true;
				}
			}
		}
		return false;
	}
}

bool FBFBossClawTrailWindowTest::RunTest(const FString& Parameters)
{
	using namespace BFBossClawTrailTestData;

	TArray<FBFBossClawPaw> Paws;
	Paws.AddDefaulted_GetRef().HitBone = TEXT("Left");
	Paws.AddDefaulted_GetRef().HitBone = TEXT("Right");
	TestEqual(TEXT("The paw is found among the window's other shapes"), BFBossClawTrailRules::FindPaw(Paws, { ShapeOn(TEXT("RightArm")), ShapeOn(TEXT("Right")) }), 1);
	TestEqual(TEXT("A window without a paw has none"), BFBossClawTrailRules::FindPaw(Paws, { ShapeOn(TEXT("Neck")), ShapeOn(TEXT("Jaw")) }), static_cast<int32>(INDEX_NONE));

	const FFloatInterval Window(2.f, 3.f);
	constexpr float Lead = 0.1f;
	constexpr float MinSpeed = 5000.f;
	// Half the boss's seconds as the montage's: it plays at twice the speed.
	const auto Drawn = [&Window](float From, float To, double Speed, float LeadSeconds)
	{
		return BFBossClawTrailRules::FindDrawnSeconds({ From, To, (To - From) * 0.5, Speed }, Window, LeadSeconds, MinSpeed);
	};
	TestFalse(TEXT("Claws below the speed draw nothing"), Drawn(2.4f, 2.5f, MinSpeed - 1.0, Lead).IsSet());
	TestTrue(TEXT("Claws at the speed draw the whole step"), FMath::IsNearlyEqual(Drawn(2.4f, 2.5f, MinSpeed, Lead).Get(0.0), 0.05, 1e-4));
	TestFalse(TEXT("Nothing before the lead"), Drawn(1.6f, 1.7f, MinSpeed, Lead).IsSet());
	TestFalse(TEXT("Nothing past the window's end"), Drawn(2.99f, 3.01f, MinSpeed, Lead).IsSet());
	TestTrue(TEXT("The lead is counted in the boss's seconds, 0.2 s of the montage"), FMath::IsNearlyEqual(Drawn(1.6f, 1.9f, MinSpeed, Lead).Get(0.0), 0.05, 1e-4));
	TestTrue(TEXT("Without a lead the step is cut where the window opens"), FMath::IsNearlyEqual(Drawn(1.6f, 2.1f, MinSpeed, 0.f).Get(0.0), 0.05, 1e-4));
	return true;
}

bool FBFBossClawTrailEdgeTest::RunTest(const FString& Parameters)
{
	const FVector Tips[] = { FVector(0.0, 0.0, 0.0), FVector(50.0, 0.0, 30.0), FVector(200.0, 0.0, 0.0) };
	const TArray<FBFBossClawTrailEdge> Claws = BFBossClawTrailRules::MakeEdges(Tips, 70.f, 10.f);
	TestEqual(TEXT("Every claw has a sheet"), Claws.Num(), 3);
	TestTrue(TEXT("A claw's sheet reaches from past its own tip toward the first claw"), Claws.Num() == 3 && Claws[1].Start.Equals(FVector(-20.0, 0.0, 30.0)) && Claws[1].End.Equals(FVector(60.0, 0.0, 30.0)));
	for (const float Width : { 0.f, -70.f })
	{
		TestEqual(FString::Printf(TEXT("Every claw has a sheet with a width of %.0f"), Width), BFBossClawTrailRules::MakeEdges(Tips, Width, 10.f).Num(), 3);
	}
	TestEqual(TEXT("A single claw has a sheet"), BFBossClawTrailRules::MakeEdges(MakeArrayView(Tips, 1), 70.f, 10.f).Num(), 1);
	return true;
}

bool FBFBossClawTrailSpeedTest::RunTest(const FString& Parameters)
{
	const FVector From[] = { FVector::ZeroVector, FVector(0.0, 100.0, 0.0), FVector(0.0, 200.0, 0.0) };
	const FVector To[] = { FVector(100.0, 0.0, 0.0), FVector(50.0, 100.0, 0.0), FVector(200.0, 200.0, 0.0) };
	TestEqual(TEXT("The slowest claw's speed"), BFBossClawTrailRules::SlowestSpeed(From, To, 0.5), 100.0);
	TestEqual(TEXT("A stopped clock has no speed"), BFBossClawTrailRules::SlowestSpeed(From, To, 0.0), 0.0);
	return true;
}

bool FBFBossClawTrailChangeTest::RunTest(const FString& Parameters)
{
	struct FCase
	{
		bool bRecording;
		bool bDrawn;
		bool bHitStop;
		EBFBossClawTrailChange Expected;
	};
	const FCase Cases[] = {
		{ false, false, false, EBFBossClawTrailChange::None },
		{ false, true, false, EBFBossClawTrailChange::Begin },
		{ true, true, false, EBFBossClawTrailChange::Add },
		{ true, false, false, EBFBossClawTrailChange::End },
		{ false, false, true, EBFBossClawTrailChange::None },
		{ false, true, true, EBFBossClawTrailChange::None },
		{ true, true, true, EBFBossClawTrailChange::MoveLast },
		{ true, false, true, EBFBossClawTrailChange::MoveLast },
	};
	for (const FCase& Case : Cases)
	{
		TestEqual(FString::Printf(TEXT("recording=%d drawn=%d hit stop=%d"), Case.bRecording, Case.bDrawn, Case.bHitStop),
			static_cast<int32>(BFBossClawTrailRules::ChooseChange(Case.bRecording, Case.bDrawn, Case.bHitStop)), static_cast<int32>(Case.Expected));
	}
	return true;
}

bool FBFBossClawTrailStepTest::RunTest(const FString& Parameters)
{
	// A sheet that hardly turns and speeds up from 1 m to 7 m between samples, as a claw does at 30 fps.
	TArray<FBFSwordTrailSample> Samples;
	double X = 0.0;
	for (int32 Index = 0; Index < 5; ++Index)
	{
		X += Index * 175.0;
		Samples.Add({ FVector(X, 0.0, 0.0), FVector(X, 200.0, X * 0.1), Index / 30.0 });
	}
	constexpr float Limit = 50.f;
	const TArray<FBFSwordTrailPoint> Points = BFSwordTrailRules::BuildPoints(Samples, Samples.Last().Time, 1.f, 360.f, Limit);
	double Longest = 0.0;
	for (int32 Index = 1; Index < Points.Num(); ++Index)
	{
		Longest = FMath::Max3(Longest, FVector::Dist(Points[Index].Hilt, Points[Index - 1].Hilt), FVector::Dist(Points[Index].Tip, Points[Index - 1].Tip));
	}
	TestTrue(FString::Printf(TEXT("Neighbouring edges are at most %.0f cm apart (longest %.1f)"), Limit, Longest), Points.Num() > 1 && Longest <= Limit + 0.01);
	return true;
}

bool FBFDragonClawTrailSettingsTest::RunTest(const FString& Parameters)
{
	const UBFBossClawTrailSettings* Settings = BFBossClawTrailTestData::LoadSettings();
	if (!TestNotNull(TEXT("The dragon has claw trail settings"), Settings))
	{
		return false;
	}
	const auto IsRefused = [Settings](TFunctionRef<void(UBFBossClawTrailSettings&)> Break)
	{
		UBFBossClawTrailSettings* Copy = DuplicateObject<UBFBossClawTrailSettings>(Settings, GetTransientPackage());
		Break(*Copy);
		FDataValidationContext Context;
		return Copy->IsDataValid(Context) == EDataValidationResult::Invalid;
	};
	TestFalse(TEXT("The dragon's settings are valid"), IsRefused([](UBFBossClawTrailSettings&) {}));
	TestTrue(TEXT("A hit bone that is not there is refused"), IsRefused([](UBFBossClawTrailSettings& Copy) { Copy.Paws[0].HitBone = TEXT("NoSuchBone"); }));
	TestTrue(TEXT("A claw bone that is not there is refused"), IsRefused([](UBFBossClawTrailSettings& Copy) { Copy.Paws[0].Claws[0].Bone = TEXT("NoSuchBone"); }));
	TestTrue(TEXT("An empty material is refused"), IsRefused([](UBFBossClawTrailSettings& Copy) { Copy.Material = nullptr; }));
	TestTrue(TEXT("A lifetime of 0 is refused"), IsRefused([](UBFBossClawTrailSettings& Copy) { Copy.Lifetime = 0.f; }));
	TestTrue(TEXT("A sheet width of 0 is refused"), IsRefused([](UBFBossClawTrailSettings& Copy) { Copy.ClawSheetWidth = 0.f; }));
	return true;
}

bool FBFDragonClawTrailEndTest::RunTest(const FString& Parameters)
{
	using namespace BFBossClawTrailTestData;

	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestNotNull(TEXT("The dragon loads"), DragonClass) || !TestNotNull(TEXT("The claw attack loads"), Attack))
	{
		return false;
	}
	FBFTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABFTrainingDummy* Player = World.Get()->SpawnActor<ABFTrainingDummy>(ABFTrainingDummy::StaticClass(), FTransform(FVector(3000.0, 0.0, 0.0)), Params);
	ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
	UBFBossClawTrailComponent* Trail = Dragon ? Dragon->FindComponentByClass<UBFBossClawTrailComponent>() : nullptr;
	if (!TestNotNull(TEXT("The player spawns"), Player) || !TestNotNull(TEXT("The dragon has a claw trail"), Trail) || !TestNotNull(TEXT("The claw trail has settings"), Trail->Settings.Get()))
	{
		return false;
	}
	Player->GetCharacterMovement()->GravityScale = 0.f;
	Dragon->GetCharacterMovement()->GravityScale = 0.f;
	const auto Tick = [&World]
	{
		++GFrameCounter;
		World.Get()->Tick(LEVELTICK_All, TickSeconds);
	};
	const auto DrawAnAttack = [&]
	{
		Dragon->GetAbilitySystemComponent()->CancelAllAbilities();
		Tick();
		bool bDrawing = Dragon->GetCombat()->StartAttack(Player, Attack);
		for (int32 Frame = 0; Frame < MaxFrames && !Trail->IsDrawing(); ++Frame)
		{
			Tick();
		}
		return bDrawing && Trail->IsDrawing();
	};
	// As GC_HitStop: the boss all but stops while its mesh shakes in real time.
	const auto IsAlwaysInHitStop = [&](TFunctionRef<bool()> Check)
	{
		USceneComponent* Shaken = Dragon->GetHitShakeComponent();
		const FVector Rest = Shaken->GetRelativeLocation();
		Dragon->CustomTimeDilation = 0.05f;
		bool bAlways = true;
		for (int32 Frame = 0; Frame < 16; ++Frame)
		{
			Shaken->SetRelativeLocation(Rest + FVector(Frame % 2 ? 3.0 : -3.0, 0.0, 0.0));
			Tick();
			bAlways &= Check();
		}
		Shaken->SetRelativeLocation(Rest);
		Dragon->CustomTimeDilation = 1.f;
		return bAlways;
	};
	Tick();

	const UBFHitSweepComponent* Sweep = Dragon->FindComponentByClass<UBFHitSweepComponent>();
	Dragon->GetCombat()->StartAttack(Player, Attack);
	for (int32 Frame = 0; Frame < MaxFrames && !Sweep->IsHitWindowActive(); ++Frame)
	{
		Tick();
	}
	TestTrue(TEXT("The window opens before the claws are fast"), Sweep->IsHitWindowActive() && !Trail->IsDrawing());
	TestTrue(TEXT("The shake of a hit stop starts no trail"), IsAlwaysInHitStop([Trail] { return !Trail->IsDrawing(); }));

	if (!TestTrue(TEXT("The claws draw a trail"), DrawAnAttack()))
	{
		return false;
	}
	TestTrue(TEXT("Hit stop holds the trail"), IsAlwaysInHitStop([Trail] { return Trail->IsDrawing(); }));
	Tick();
	TestFalse(TEXT("The shake leaves no jagged part in the trail"), IsJagged(*Trail));

	Dragon->GetAbilitySystemComponent()->CancelAllAbilities();
	TestFalse(TEXT("A cancelled attack draws no more"), Trail->IsDrawing());
	TestFalse(TEXT("What it drew does not vanish at once"), Trail->IsEmpty());
	for (float Seconds = 0.f; Seconds < Trail->Settings->Lifetime + TickSeconds * 2.f; Seconds += TickSeconds)
	{
		Tick();
	}
	TestTrue(TEXT("It is gone after its lifetime"), Trail->IsEmpty());

	if (TestTrue(TEXT("The next attack draws again"), DrawAnAttack()))
	{
		Dragon->ResetForRetry();
		TestTrue(TEXT("A retry clears the trail at once"), Trail->IsEmpty());
	}
	return true;
}

bool FBFDragonClawTrailWidthTest::RunTest(const FString& Parameters)
{
	using namespace BFBossClawTrailTestData;

	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	const UBFBossClawTrailSettings* Settings = LoadSettings();
	if (!TestNotNull(TEXT("The dragon loads"), DragonClass) || !TestNotNull(TEXT("The claw attack loads"), Attack) || !TestNotNull(TEXT("The settings load"), Settings))
	{
		return false;
	}
	FBFTestWorld World;
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ABFTrainingDummy* Player = World.Get()->SpawnActor<ABFTrainingDummy>(ABFTrainingDummy::StaticClass(), FTransform(FVector(3000.0, 0.0, 0.0)), Params);
	ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
	UBFBossClawTrailComponent* Trail = Dragon ? Dragon->FindComponentByClass<UBFBossClawTrailComponent>() : nullptr;
	if (!TestNotNull(TEXT("The player spawns"), Player) || !TestNotNull(TEXT("The dragon has a claw trail"), Trail))
	{
		return false;
	}
	Player->GetCharacterMovement()->GravityScale = 0.f;
	Dragon->GetCharacterMovement()->GravityScale = 0.f;
	UBFBossClawTrailSettings* Tuned = DuplicateObject<UBFBossClawTrailSettings>(Settings, GetTransientPackage());
	Trail->Settings = Tuned;
	const auto Tick = [&World]
	{
		++GFrameCounter;
		World.Get()->Tick(LEVELTICK_All, TickSeconds);
	};
	const auto IsEveryClawDrawn = [Trail, Tuned]
	{
		int32 Drawn = 0;
		for (int32 Section = 0; Section < Trail->GetNumSections(); ++Section)
		{
			Drawn += !Trail->GetProcMeshSection(Section)->ProcVertexBuffer.IsEmpty();
		}
		return Drawn == Tuned->Paws[0].Claws.Num();
	};
	Tick();
	Dragon->GetCombat()->StartAttack(Player, Attack);
	for (int32 Frame = 0; Frame < MaxFrames && !Trail->IsDrawing(); ++Frame)
	{
		Tick();
	}
	if (!TestTrue(TEXT("The claws draw a trail"), Trail->IsDrawing()))
	{
		return false;
	}
	// The tuning panel can set any width while the trail is drawn.
	for (const bool bHitStop : { false, true })
	{
		Dragon->CustomTimeDilation = bHitStop ? 0.05f : 1.f;
		for (const float Width : { 0.f, -50.f, 70.f })
		{
			Tuned->ClawSheetWidth = Width;
			Tick();
			TestTrue(FString::Printf(TEXT("Every claw keeps its sheet at a width of %.0f (hit stop %d)"), Width, bHitStop), Trail->IsDrawing() && IsEveryClawDrawn());
		}
	}
	return true;
}

bool FBFDragonClawTrailSlamTest::RunTest(const FString& Parameters)
{
	using namespace BFBossClawTrailTestData;

	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	if (!TestNotNull(TEXT("The dragon loads"), DragonClass))
	{
		return false;
	}
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, SlamPaths[Side]);
		FBFTestWorld World;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ABFTrainingDummy* Player = World.Get()->SpawnActor<ABFTrainingDummy>(ABFTrainingDummy::StaticClass(), FTransform(FVector(3000.0, 0.0, 0.0)), Params);
		ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
		const UBFBossClawTrailComponent* Trail = Dragon ? Dragon->FindComponentByClass<UBFBossClawTrailComponent>() : nullptr;
		if (!TestNotNull(TEXT("The slam loads"), Attack) || !TestNotNull(TEXT("The player spawns"), Player) || !TestNotNull(TEXT("The dragon has a claw trail"), Trail)
			|| !TestTrue(TEXT("The claw trail has both paws"), Trail->Settings && Trail->Settings->Paws.Num() == 2))
		{
			return false;
		}
		Player->GetCharacterMovement()->GravityScale = 0.f;
		Dragon->GetCharacterMovement()->GravityScale = 0.f;
		const FBFBossClaw& Claw = Trail->Settings->Paws[Side].Claws[0];
		const auto TipHeight = [Dragon, &Claw] { return Dragon->GetMesh()->GetSocketTransform(Claw.Bone).TransformPosition(Claw.TipOffset).Z; };
		World.Get()->Tick(LEVELTICK_All, TickSeconds);
		Dragon->GetCombat()->StartAttack(Player, Attack);
		int32 Drawn = 0;
		double SlowestFall = UE_DOUBLE_BIG_NUMBER;
		for (int32 Frame = 0; Frame < MaxFrames; ++Frame)
		{
			const double Before = TipHeight();
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
			if (Trail->IsDrawing())
			{
				++Drawn;
				SlowestFall = FMath::Min(SlowestFall, (Before - TipHeight()) / TickSeconds);
			}
		}
		TestTrue(FString::Printf(TEXT("%s draws a trail"), *Attack->GetName()), Drawn > 0);
		TestTrue(FString::Printf(TEXT("%s draws only while the claws come down (slowest %.0f cm/s)"), *Attack->GetName(), SlowestFall), SlowestFall > 1000.0);
	}
	return true;
}

#endif
