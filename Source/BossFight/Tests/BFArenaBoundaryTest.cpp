#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Arena/BFArenaBoundary.h"
#include "Arena/BFArenaBoundaryRules.h"
#include "Arena/BFArenaBoundarySettings.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFCollisionChannels.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/Material.h"
#include "Tests/AutomationCommon.h"
#include "Tests/BFTestPIE.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaCanReachTest, "BossFight.Arena.CanReach",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaRoomTest, "BossFight.Arena.Room",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaCanReachFollowsRadiusTest, "BossFight.Arena.CanReachFollowsRadius",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaWallFollowsRadiusTest, "BossFight.Arena.WallFollowsRadius",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaRingWithoutBlocksTest, "BossFight.Arena.RingWithoutBlocks",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaCookedGameRingsTest, "BossFight.Arena.CookedGameRings",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaMapBoundaryTest, "BossFight.Arena.MapBoundary",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFArenaBoundaryTestData
{
	const TCHAR* const ArenaMap = TEXT("/Game/_BossFight/Maps/Arena");
	const TCHAR* const SettingsPath = TEXT("/Game/_BossFight/Maps/DA_Arena_Boundary.DA_Arena_Boundary");
	const FVector Center(-1000.f, 0.f, 0.f);
	constexpr float Radius = 5000.f;
	constexpr float WideRadius = 6000.f;
	constexpr float BodyMargin = 1500.f;
	constexpr float BossMargin = 900.f;
	constexpr float WallSetback = 2600.f;
	constexpr float NearWallSetback = 800.f;
	constexpr float CapsuleRadius = 34.f;
	constexpr float CapsuleHalfHeight = 88.f;
	constexpr float CameraProbeRadius = 10.f;
	// A blocked shape stands this close to its ring at least, so the ring stands at its radius and not somewhere inside.
	constexpr float RingSlack = 20.f;
	constexpr double StartPlayTimeout = 60.0;
	constexpr double EndPlayTimeout = 30.0;

	ABFArenaBoundary* SpawnBoundary(UWorld& World, float BoundaryRadius, float BoundaryWallSetback = WallSetback)
	{
		UBFArenaBoundarySettings* Settings = NewObject<UBFArenaBoundarySettings>();
		Settings->Radius = BoundaryRadius;
		Settings->BodyMargin = BodyMargin;
		Settings->BossMargin = BossMargin;
		Settings->WallSetback = BoundaryWallSetback;
		const FTransform Transform(Center);
		ABFArenaBoundary* Boundary = World.SpawnActorDeferred<ABFArenaBoundary>(ABFArenaBoundary::StaticClass(), Transform, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Boundary->SetSettings(Settings);
		Boundary->FinishSpawning(Transform);
		return Boundary;
	}

	FVector DirectionAt(float Degrees)
	{
		return FRotator(0.f, Degrees, 0.f).Vector();
	}

	// The sweep that the character movement does with this capsule.
	bool SweepCapsule(const UWorld& World, const UCapsuleComponent& Capsule, const FVector& Start, const FVector& End, FHitResult& OutHit)
	{
		return World.SweepSingleByChannel(OutHit, Start, End, FQuat::Identity, Capsule.GetCollisionObjectType(),
			FCollisionShape::MakeCapsule(CapsuleRadius, CapsuleHalfHeight), FCollisionQueryParams::DefaultQueryParam,
			FCollisionResponseParams(Capsule.GetCollisionResponseToChannels()));
	}
}

bool FBFArenaCanReachTest::RunTest(const FString& Parameters)
{
	using namespace BFArenaBoundaryTestData;

	const auto CanReach = [](const FVector& Start, const FVector& Direction, float Distance, float Margin = BodyMargin)
	{
		return BFArenaBoundaryRules::CanReach(Center, Radius, Margin, Start, Direction, Distance);
	};
	const FVector Forward = FVector::ForwardVector;

	TestTrue(TEXT("34.9 m from the centre is reachable"), CanReach(Center, Forward, 3490.f));
	TestTrue(TEXT("35 m from the centre, on the edge, is reachable"), CanReach(Center, Forward, 3500.f));
	TestFalse(TEXT("35.1 m from the centre is not reachable"), CanReach(Center, Forward, 3510.f));
	TestTrue(TEXT("The distance counts from the start, backward from the world origin"), CanReach(FVector::ZeroVector, -Forward, 4490.f));
	TestFalse(TEXT("The centre is not the world origin"), CanReach(FVector::ZeroVector, Forward, 2510.f));

	const FVector NearWall = Center + Forward * 4500.f;
	TestTrue(TEXT("A start in the margin may move inward"), CanReach(NearWall, -Forward, 2000.f));
	TestFalse(TEXT("A start in the margin may not stay in the margin"), CanReach(NearWall, -Forward, 990.f));
	TestFalse(TEXT("A start in the margin may not move outward"), CanReach(NearWall, Forward, 100.f));
	TestFalse(TEXT("A move across the whole circle ends in the other margin"), CanReach(NearWall, -Forward, 8010.f));

	TestTrue(TEXT("The height of the start does not count"), CanReach(Center + FVector(0.f, 0.f, 9000.f), Forward, 3490.f));
	TestFalse(TEXT("The slope of the direction does not shorten the move"), CanReach(Center, FVector(1.f, 0.f, 5.f), 3510.f));
	TestTrue(TEXT("The length of the direction does not count"), CanReach(Center, Forward * 100.f, 3490.f));

	TestTrue(TEXT("A move of zero length stays reachable"), CanReach(Center, Forward, 0.f));
	TestFalse(TEXT("A zero direction"), CanReach(Center, FVector::ZeroVector, 100.f));
	TestFalse(TEXT("A vertical direction"), CanReach(Center, FVector::UpVector, 100.f));
	TestFalse(TEXT("A negative distance"), CanReach(Center, Forward, -100.f));
	TestFalse(TEXT("A margin wider than the radius"), CanReach(Center, Forward, 0.f, 5100.f));
	return true;
}

bool FBFArenaRoomTest::RunTest(const FString& Parameters)
{
	using namespace BFArenaBoundaryTestData;

	const auto Room = [](const FVector& Start, const FVector& Direction, float Margin = BossMargin)
	{
		return BFArenaBoundaryRules::GetRoom(Center, Radius, Margin, Start, Direction);
	};
	const FVector Forward = FVector::ForwardVector;
	const FVector Right = FVector::RightVector;

	TestEqual(TEXT("From the centre to the ring"), Room(Center, Forward), 4100.f, 0.1f);
	TestEqual(TEXT("From 30 m outward"), Room(Center + Forward * 3000.f, Forward), 1100.f, 0.1f);
	TestEqual(TEXT("From 30 m inward, across the circle"), Room(Center + Forward * 3000.f, -Forward), 7100.f, 0.1f);
	TestEqual(TEXT("From 9 m to the side, along the chord"), Room(Center + Right * 900.f, Forward), 4000.f, 0.1f);
	TestEqual(TEXT("From outside the ring, inward and out on the other side"), Room(Center + Forward * 4500.f, -Forward), 8600.f, 0.1f);
	TestEqual(TEXT("From outside the ring, outward"), Room(Center + Forward * 4500.f, Forward), 0.f);
	TestEqual(TEXT("From outside the ring, past the circle"), Room(Center + Forward * 4500.f, Right), 0.f);
	TestEqual(TEXT("The slope of the direction does not count"), Room(Center, FVector(1.f, 0.f, 5.f)), 4100.f, 0.1f);
	TestEqual(TEXT("A zero direction"), Room(Center, FVector::ZeroVector), 0.f);
	TestEqual(TEXT("A margin wider than the radius"), Room(Center, Forward, 5100.f), 0.f);

	FBFTestWorld World;
	TestTrue(TEXT("Without a boundary there is no limit"), ABFArenaBoundary::GetBossRoom(World.Get(), Center, Forward, 50.f) > 1.e6f);
	SpawnBoundary(*World.Get(), Radius);
	TestEqual(TEXT("The boss's room ends the margin inside the boss's ring"), ABFArenaBoundary::GetBossRoom(World.Get(), Center, Forward, 50.f), 4050.f, 0.1f);
	return true;
}

bool FBFArenaCanReachFollowsRadiusTest::RunTest(const FString& Parameters)
{
	using namespace BFArenaBoundaryTestData;

	const FVector Directions[] = { FVector::ForwardVector, FVector::BackwardVector, FVector::RightVector, FVector::LeftVector };
	const auto CountReachable = [&Directions](const UWorld* World, float Distance)
	{
		int32 Count = 0;
		for (const FVector& Direction : Directions)
		{
			Count += ABFArenaBoundary::CanReach(World, Center, Direction, Distance) ? 1 : 0;
		}
		return Count;
	};

	{
		FBFTestWorld World;
		TestEqual(TEXT("Without a boundary no direction is reachable"), CountReachable(World.Get(), 0.f), 0);
		TestEqual(TEXT("Without a world no direction is reachable"), CountReachable(nullptr, 0.f), 0);
	}
	{
		FBFTestWorld World;
		SpawnBoundary(*World.Get(), Radius);
		TestEqual(TEXT("Radius 50 m: 30 m is reachable in every direction"), CountReachable(World.Get(), 3000.f), 4);
		TestEqual(TEXT("Radius 50 m: 40 m is reachable in no direction"), CountReachable(World.Get(), 4000.f), 0);
	}
	{
		FBFTestWorld World;
		SpawnBoundary(*World.Get(), WideRadius);
		TestEqual(TEXT("Radius 60 m: 40 m is reachable in every direction"), CountReachable(World.Get(), 4000.f), 4);
	}
	{
		FBFTestWorld World;
		AddExpectedError(TEXT("has no settings"), EAutomationExpectedErrorFlags::Contains, 1);
		World.Spawn<ABFArenaBoundary>();
		TestEqual(TEXT("A boundary without settings: no direction is reachable"), CountReachable(World.Get(), 0.f), 0);
	}
	return true;
}

bool FBFArenaWallFollowsRadiusTest::RunTest(const FString& Parameters)
{
	using namespace BFArenaBoundaryTestData;

	const UCapsuleComponent& PlayerCapsule = *GetDefault<ABFPlayerCharacter>()->GetCapsuleComponent();
	const UCapsuleComponent& BossCapsule = *GetDefault<ABFBossCharacter>()->GetCapsuleComponent();
	const float CurbHeight = GetDefault<UBFArenaBoundarySettings>()->CurbHeight;
	const int32 Segments = GetDefault<UBFArenaBoundarySettings>()->WallSegments;
	for (const float CircleRadius : { Radius, WideRadius })
	{
		for (const float Setback : { WallSetback, NearWallSetback })
		{
			FBFTestWorld World;
			SpawnBoundary(*World.Get(), CircleRadius, Setback);
			const FVector Start = Center + FVector(0.f, 0.f, CapsuleHalfHeight + 2.f);
			const FVector LowStart = Center + FVector(0.f, 0.f, CurbHeight * 0.5f);
			const FVector HighStart = Start + FVector(0.f, 0.f, CurbHeight);
			// Every middle of a segment and every joint between two.
			const int32 DirectionCount = Segments * 2;
			for (int32 Index = 0; Index < DirectionCount; ++Index)
			{
				const float Degrees = 360.f * Index / DirectionCount;
				const FVector Travel = DirectionAt(Degrees) * (CircleRadius + Setback + 1000.f);
				const FString Where = FString::Printf(TEXT("Radius %.0f, wall +%.0f, %.1f degrees"), CircleRadius, Setback, Degrees);
				const auto TestStop = [this, &Where](const TCHAR* What, bool bBlocked, const FHitResult& Hit, float RingRadius, float ShapeRadius)
				{
					if (TestTrue(FString::Printf(TEXT("%s: the %s is stopped"), *Where, What), bBlocked))
					{
						const float Distance = FVector::Dist2D(Hit.Location, Center);
						TestTrue(FString::Printf(TEXT("%s: the %s stops inside its ring (%.1f of %.0f cm)"), *Where, What, Distance, RingRadius), Distance < RingRadius);
						TestTrue(FString::Printf(TEXT("%s: the %s stops at its ring (%.1f of %.0f cm)"), *Where, What, Distance, RingRadius), Distance > RingRadius - ShapeRadius - RingSlack);
					}
				};

				FHitResult Hit;
				TestStop(TEXT("player"), SweepCapsule(*World.Get(), PlayerCapsule, Start, Start + Travel, Hit), Hit, CircleRadius, CapsuleRadius);
				TestStop(TEXT("player above the curb"), SweepCapsule(*World.Get(), PlayerCapsule, HighStart, HighStart + Travel, Hit), Hit, CircleRadius, CapsuleRadius);
				TestStop(TEXT("boss"), SweepCapsule(*World.Get(), BossCapsule, Start, Start + Travel, Hit), Hit, CircleRadius - BossMargin, CapsuleRadius);
				const FCollisionShape CameraProbe = FCollisionShape::MakeSphere(CameraProbeRadius);
				TestStop(TEXT("camera at the height of the curb"), World.Get()->SweepSingleByChannel(Hit, LowStart, LowStart + Travel, FQuat::Identity, ECC_Camera, CameraProbe),
					Hit, CircleRadius + Setback, CameraProbeRadius);
				// The objects of UBFBossProjectileComponent::FindWorldImpact.
				FCollisionObjectQueryParams ProjectileTargets(FCollisionObjectQueryParams::InitType::AllStaticObjects);
				ProjectileTargets.AddObjectTypesToQuery(ECC_WorldDynamic);
				TestStop(TEXT("boss projectile above the curb"), World.Get()->SweepSingleByObjectType(Hit, Start, Start + Travel, FQuat::Identity, ProjectileTargets, CameraProbe),
					Hit, CircleRadius + Setback, CameraProbeRadius);
			}
		}
	}
	return true;
}

// A ring without blocks stops nothing, so it must not stay silent.
bool FBFArenaRingWithoutBlocksTest::RunTest(const FString& Parameters)
{
	using namespace BFArenaBoundaryTestData;

	constexpr float Height = 30.f;
	constexpr float Thickness = 100.f;
	constexpr int32 Segments = 72;
	TestEqual(TEXT("A ring has one block per segment"), BFArenaBoundaryRules::MakeRingBlocks(Radius, Height, Thickness, Segments).Num(), Segments);
	TestEqual(TEXT("Three segments are enough"), BFArenaBoundaryRules::MakeRingBlocks(Radius, Height, Thickness, 3).Num(), 3);
	TestEqual(TEXT("Radius 0: no blocks"), BFArenaBoundaryRules::MakeRingBlocks(0.f, Height, Thickness, Segments).Num(), 0);
	TestEqual(TEXT("Negative radius: no blocks"), BFArenaBoundaryRules::MakeRingBlocks(-1.f, Height, Thickness, Segments).Num(), 0);
	TestEqual(TEXT("Height 0: no blocks"), BFArenaBoundaryRules::MakeRingBlocks(Radius, 0.f, Thickness, Segments).Num(), 0);
	TestEqual(TEXT("Thickness 0: no blocks"), BFArenaBoundaryRules::MakeRingBlocks(Radius, Height, 0.f, Segments).Num(), 0);
	TestEqual(TEXT("Two segments: no blocks"), BFArenaBoundaryRules::MakeRingBlocks(Radius, Height, Thickness, 2).Num(), 0);

	// The circle is as small as the boss's margin, so the boss's ring has no radius. OnConstruction and PostInitializeComponents both report it.
	FBFTestWorld World;
	AddExpectedError(TEXT("the ring BossBounds of radius 0 .* has no blocks"), EAutomationExpectedErrorFlags::Contains, 2);
	const ABFArenaBoundary* Boundary = SpawnBoundary(*World.Get(), BossMargin);
	TInlineComponentArray<UInstancedStaticMeshComponent*> Rings(Boundary);
	for (const UInstancedStaticMeshComponent* Ring : Rings)
	{
		const int32 Expected = Ring->GetFName() == TEXT("BossBounds") ? 0 : Boundary->GetSettings()->WallSegments;
		TestEqual(FString::Printf(TEXT("The blocks of the ring %s"), *Ring->GetName()), Ring->GetInstanceCount(), Expected);
	}
	return true;
}

// A cooked game loads the map without OnConstruction, so PostInitializeComponents alone has to build the rings. The editor and PIE construct
// the actors, so the rings are emptied here first.
bool FBFArenaCookedGameRingsTest::RunTest(const FString& Parameters)
{
	using namespace BFArenaBoundaryTestData;

	FBFTestWorld World;
	ABFArenaBoundary* Boundary = SpawnBoundary(*World.Get(), Radius);
	TInlineComponentArray<UInstancedStaticMeshComponent*> Rings(Boundary);
	TestEqual(TEXT("The boundary has the curb, the wall and the two hidden rings"), Rings.Num(), 4);
	for (UInstancedStaticMeshComponent* Ring : Rings)
	{
		Ring->ClearInstances();
	}

	Boundary->PostInitializeComponents();

	for (const UInstancedStaticMeshComponent* Ring : Rings)
	{
		TestEqual(FString::Printf(TEXT("The ring %s stands without OnConstruction"), *Ring->GetName()), Ring->GetInstanceCount(), Boundary->GetSettings()->WallSegments);
	}
	return true;
}

bool FBFArenaMapBoundaryTest::RunTest(const FString& Parameters)
{
	using namespace BFArenaBoundaryTestData;

	// The editor sets a missing usage in memory when a ring with these settings registers, a packaged game does not. So the saved usage shows
	// only as long as nothing has loaded the settings before.
	const bool bLoadedBefore = FindObject<UBFArenaBoundarySettings>(nullptr, SettingsPath) != nullptr;
	const UBFArenaBoundarySettings* SavedSettings = LoadObject<UBFArenaBoundarySettings>(nullptr, SettingsPath);
	if (!TestNotNull(TEXT("The boundary's settings load"), SavedSettings) || !TestNotNull(TEXT("The wall has a material"), SavedSettings->WallMaterial.Get()))
	{
		return false;
	}
	if (bLoadedBefore)
	{
		AddInfo(TEXT("The saved usage of the wall's material is not checked: the settings were in memory before this test. Run the test in a new editor."));
	}
	else
	{
		TestTrue(TEXT("The wall's material is saved for instanced meshes"), SavedSettings->WallMaterial->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes));
	}
	const FString BaseMaterialPath = SavedSettings->WallMaterial->GetMaterial()->GetPathName();
	TestTrue(FString::Printf(TEXT("The wall's material is the project's own down to its base (%s)"), *BaseMaterialPath), BaseMaterialPath.StartsWith(TEXT("/Game/_BossFight/")));

	// This starts PIE. The last commands end it on every path, so the tests after this one do not find a PIE world.
	if (!TestTrue(TEXT("The Arena map opens"), AutomationOpenMap(ArenaMap)))
	{
		return false;
	}
	const auto FindStartedWorld = []() -> UWorld*
	{
		UWorld* World = BFTestPIE::FindPIEWorld();
		const APlayerController* Controller = World && World->HasBegunPlay() ? World->GetFirstPlayerController() : nullptr;
		return Controller && Controller->GetPawn() ? World : nullptr;
	};
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([FindStartedWorld]() { return FindStartedWorld() != nullptr; }, [this]()
	{
		AddError(TEXT("PIE did not start the Arena map"));
		return true;
	}, StartPlayTimeout));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this, FindStartedWorld, SavedSettings]()
	{
		UWorld* World = FindStartedWorld();
		if (!World)
		{
			return true;
		}
		TArray<ABFArenaBoundary*> Boundaries;
		for (TActorIterator<ABFArenaBoundary> It(World); It; ++It)
		{
			Boundaries.Add(*It);
		}
		if (!TestEqual(TEXT("The map has one boundary"), Boundaries.Num(), 1) || !TestTrue(TEXT("The boundary uses the arena's settings"), Boundaries[0]->GetSettings() == SavedSettings))
		{
			return true;
		}
		const ABFArenaBoundary* Boundary = Boundaries[0];
		const int32 Segments = SavedSettings->WallSegments;

		TInlineComponentArray<UInstancedStaticMeshComponent*> Rings(Boundary);
		TestEqual(TEXT("The boundary has the curb, the wall and the two hidden rings"), Rings.Num(), 4);
		for (const UInstancedStaticMeshComponent* Ring : Rings)
		{
			TestEqual(FString::Printf(TEXT("The ring %s stands in the running game"), *Ring->GetName()), Ring->GetInstanceCount(), Segments);
		}

		const auto TestInside = [this, World, Boundary, Segments](const TCHAR* Name, const AActor* Actor, const UCapsuleComponent* Capsule, ECollisionChannel Bounds, float RingRadius)
		{
			if (!TestNotNull(FString::Printf(TEXT("The map has the %s"), Name), Actor) || !TestNotNull(FString::Printf(TEXT("The %s has a capsule"), Name), Capsule))
			{
				return;
			}
			const float InnerDistance = BFArenaBoundaryRules::GetRingInnerDistance(RingRadius, Segments);
			const float Reach = FVector::Dist2D(Actor->GetActorLocation(), Boundary->GetActorLocation()) + Capsule->GetScaledCapsuleRadius();
			TestTrue(FString::Printf(TEXT("The %s stands inside its ring (%.0f of %.0f cm)"), Name, Reach, InnerDistance), Reach < InnerDistance);
			TArray<FOverlapResult> Overlaps;
			World->OverlapMultiByObjectType(Overlaps, Actor->GetActorLocation(), FQuat::Identity, FCollisionObjectQueryParams(Bounds), Capsule->GetCollisionShape());
			TestEqual(FString::Printf(TEXT("The %s does not touch its ring"), Name), Overlaps.Num(), 0);
		};
		TActorIterator<APlayerStart> PlayerStart(World);
		TestInside(TEXT("player start"), PlayerStart ? *PlayerStart : nullptr, PlayerStart ? PlayerStart->GetCapsuleComponent() : nullptr,
			BFCollisionChannels::PlayerBounds, SavedSettings->Radius);
		TActorIterator<ABFBossCharacter> Dragon(World);
		TestInside(TEXT("dragon"), Dragon ? *Dragon : nullptr, Dragon ? Dragon->GetCapsuleComponent() : nullptr,
			BFCollisionChannels::BossBounds, SavedSettings->Radius - SavedSettings->BossMargin);

		// A blueprint that saved its own responses would drop the ones of the class.
		const ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(World->GetFirstPlayerController()->GetPawn());
		if (TestNotNull(TEXT("The player's character"), Player) && Dragon)
		{
			TestTrue(TEXT("The player is stopped at the curb"), Player->GetCapsuleComponent()->GetCollisionResponseToChannel(BFCollisionChannels::PlayerBounds) == ECR_Block);
			TestTrue(TEXT("The player walks through the boss's ring"), Player->GetCapsuleComponent()->GetCollisionResponseToChannel(BFCollisionChannels::BossBounds) == ECR_Ignore);
			TestTrue(TEXT("The dragon is stopped at its ring"), Dragon->GetCapsuleComponent()->GetCollisionResponseToChannel(BFCollisionChannels::BossBounds) == ECR_Block);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FFunctionLatentCommand([this]()
	{
		FString Error;
		if (!BFTestPIE::RequestClosePIEWindow(Error))
		{
			AddError(Error);
		}
		return true;
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FUntilCommand([]() { return BFTestPIE::FindPIEWorld() == nullptr; }, [this]()
	{
		AddError(TEXT("PIE did not end"));
		return true;
	}, EndPlayTimeout));
	return true;
}

#endif
