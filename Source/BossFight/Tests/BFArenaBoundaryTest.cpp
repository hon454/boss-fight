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
#include "Tests/BFTestArenaBoundary.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaCanReachTest, "BossFight.Arena.CanReach",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaWalkDirectionTest, "BossFight.Arena.WalkDirection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaRoomTest, "BossFight.Arena.Room",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaCanReachFollowsRadiusTest, "BossFight.Arena.CanReachFollowsRadius",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaWallFollowsRadiusTest, "BossFight.Arena.WallFollowsRadius",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaCookedGameRingsTest, "BossFight.Arena.CookedGameRings",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFArenaWallMaterialTest, "BossFight.Arena.WallMaterial",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFArenaBoundaryTestData
{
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

// Spec Q-101 AC1 and R1: the boss walks where the arena is widest in front of it, past the player at a side.
bool FBFArenaWalkDirectionTest::RunTest(const FString& Parameters)
{
	using namespace BFArenaBoundaryTestData;

	constexpr float Margin = 1500.f;
	// A degree more than the search's step.
	constexpr float AngleTolerance = 1.1f;
	const FVector Out = FVector::ForwardVector;
	const auto Direction = [](float Yaw) { return FRotator(0.f, Yaw, 0.f).Vector(); };
	const auto MakeQuery = [&Direction](const FVector& Start, float FacingYaw, float PlayerAngle, float PlayerDistance)
	{
		FBFWalkQuery Query;
		Query.Start = Start;
		Query.Facing = Direction(FacingYaw);
		Query.Target = Start + Direction(FacingYaw + PlayerAngle) * PlayerDistance;
		Query.Distance = 1000.f;
		Query.HeadReach = 1500.f;
		Query.SideDistance = 700.f;
		Query.MaxAngle = 60.f;
		Query.WideMaxAngle = 90.f;
		return Query;
	};
	const auto Side = [](const FBFWalkQuery& Query, const FVector& Way) { return BFArenaBoundaryRules::GetSideDistance(Query.Start, Way, Query.Distance + Query.HeadReach, Query.Target); };
	const auto Find = [](const FBFWalkQuery& Query) { return BFArenaBoundaryRules::FindWalkDirection(Center, Radius, Margin, Query); };
	const auto FindAngle = [&](const FBFWalkQuery& Query)
	{
		return static_cast<float>(FRotator::NormalizeAxis(Find(Query).Rotation().Yaw - Query.Facing.Rotation().Yaw));
	};

	TestEqual(TEXT("The side distance of a point beside the way"), BFArenaBoundaryRules::GetSideDistance(Center, Out, 1000.f, Center + FVector(400.f, -300.f, 200.f)), 300.f, 0.1f);
	TestEqual(TEXT("The side distance of a point behind the start"), BFArenaBoundaryRules::GetSideDistance(Center, Out, 1000.f, Center + FVector(-400.f, 300.f, 0.f)), 500.f, 0.1f);
	TestEqual(TEXT("The side distance of a point past the end"), BFArenaBoundaryRules::GetSideDistance(Center, Out, 1000.f, Center + FVector(1400.f, 300.f, 0.f)), 500.f, 0.1f);

	constexpr float Behind = 180.f;
	constexpr float Far = 1000.f;
	TestEqual(TEXT("In the middle: straight ahead"), FindAngle(MakeQuery(Center, 70.f, Behind, Far)), 0.f, AngleTolerance);
	TestEqual(TEXT("With the centre in front: toward it"), FindAngle(MakeQuery(Center + Out * 2000.f, 150.f, Behind, Far)), 30.f, AngleTolerance);
	TestEqual(TEXT("Along the edge: as far inward as the walk may go"), FindAngle(MakeQuery(Center + Out * 3400.f, 90.f, Behind, Far)), 60.f, AngleTolerance);
	TestEqual(TEXT("A far wall ahead: past it, without turning around"), FMath::Abs(FindAngle(MakeQuery(Center + Out * 2460.f, 0.f, Behind, Far))), 60.f, AngleTolerance);
	TestEqual(TEXT("A close wall ahead: around to the centre, though there is room along it"), FMath::Abs(FindAngle(MakeQuery(Center + Out * 3000.f, 0.f, Behind, Far))), 180.f, AngleTolerance);
	TestEqual(TEXT("Outside the edge, facing out: around to the centre"), FMath::Abs(FindAngle(MakeQuery(Center + Out * 4000.f, 0.f, Behind, Far))), 180.f, AngleTolerance);

	{
		const FBFWalkQuery Query = MakeQuery(Center, 0.f, 0.f, 1000.f);
		const float Angle = FMath::Abs(FindAngle(Query));
		TestTrue(FString::Printf(TEXT("A player 10 m in front: past him, no farther aside than it must (%.1f degrees)"), Angle), Angle >= 44.f && Angle <= 46.f);
	}
	TestEqual(TEXT("A player 7.5 m in front: wider than usual"), FMath::Abs(FindAngle(MakeQuery(Center, 0.f, 0.f, 750.f))), 69.f, AngleTolerance);
	TestEqual(TEXT("A player 5 m in front: at a right angle, the farthest that a way passes him"), FMath::Abs(FindAngle(MakeQuery(Center, 0.f, 0.f, 500.f))), 90.f, 3.f);
	TestTrue(TEXT("A player right beside the boss: away from him, not across him"), FindAngle(MakeQuery(Center, 0.f, 90.f, 200.f)) <= 0.f);
	TestEqual(TEXT("A player at the side: straight ahead passes him"), FindAngle(MakeQuery(Center, 0.f, 90.f, 800.f)), 0.f, AngleTolerance);
	TestEqual(TEXT("A player between the boss and the wall does not change the way"), FindAngle(MakeQuery(Center + Out * 3400.f, 90.f, -90.f, 800.f)), 60.f, AngleTolerance);
	{
		// The widest way, 60 degrees inward, goes through him.
		const FBFWalkQuery Query = MakeQuery(Center + Out * 2460.f, 90.f, 60.f, 1000.f);
		const float Angle = FindAngle(Query);
		TestTrue(FString::Printf(TEXT("A player on the way from the wall: past him at the nearer side (%.1f degrees)"), Angle), Angle > 0.f && Angle < 17.f);
	}

	int32 Kinds[4] = {};
	for (const float FromCenter : { 300.f, 2460.f, 3400.f })
	{
		for (float FacingYaw = -180.f; FacingYaw < 180.f; FacingYaw += 45.f)
		{
			for (float PlayerAngle = -180.f; PlayerAngle < 180.f; PlayerAngle += 30.f)
			{
				for (const float PlayerDistance : { 200.f, 600.f, 800.f, 1000.f })
				{
					const FBFWalkQuery Query = MakeQuery(Center + Out * FromCenter, FacingYaw, PlayerAngle, PlayerDistance);
					const auto Room = [&Query](const FVector& Way) { return BFArenaBoundaryRules::GetRoom(Center, Radius, Margin, Query.Start, Way); };
					// The most room past the player in front, then up to the wide angle, and the best side distance.
					bool bRoomInFront = false;
					float InFront = 0.f;
					float Wide = 0.f;
					float FarthestSide = -1.f;
					for (float Angle = -Query.WideMaxAngle; Angle <= Query.WideMaxAngle; Angle += 5.f)
					{
						const FVector Way = Direction(FacingYaw + Angle);
						if (Room(Way) < Query.Distance)
						{
							continue;
						}
						bRoomInFront |= FMath::Abs(Angle) <= Query.MaxAngle;
						FarthestSide = FMath::Max(FarthestSide, Side(Query, Way));
						if (Side(Query, Way) >= Query.SideDistance)
						{
							Wide = FMath::Max(Wide, Room(Way));
							InFront = FMath::Abs(Angle) <= Query.MaxAngle ? FMath::Max(InFront, Room(Way)) : InFront;
						}
					}
					const FVector Found = Find(Query);
					const float Angle = FMath::Abs(FindAngle(Query));
					const FString Where = FString::Printf(TEXT("%.0f cm out, facing %.0f, player at %.0f degrees and %.0f cm: %.0f degrees, room %.0f, side %.0f"), FromCenter, FacingYaw, PlayerAngle, PlayerDistance,
						Angle, Room(Found), Side(Query, Found));
					constexpr float Same = 2.f;
					if (!bRoomInFront)
					{
						++Kinds[3];
						TestTrue(Where + TEXT(". The centre"), FVector::DotProduct(Found, (Center - Query.Start).GetSafeNormal2D()) > 0.999f);
					}
					else if (InFront > 0.f)
					{
						++Kinds[0];
						TestTrue(Where + TEXT(". The widest way in front past the player"), Angle <= Query.MaxAngle + 0.1f && Side(Query, Found) >= Query.SideDistance && Room(Found) >= InFront - Same);
					}
					else if (Wide > 0.f)
					{
						++Kinds[1];
						TestTrue(Where + TEXT(". The widest way past the player"), Angle <= Query.WideMaxAngle + 0.1f && Side(Query, Found) >= Query.SideDistance && Room(Found) >= Wide - Same);
					}
					else
					{
						++Kinds[2];
						TestTrue(Where + TEXT(". The way that passes the player farthest"), Room(Found) >= Query.Distance && Side(Query, Found) >= FMath::Min(FarthestSide, Query.SideDistance) - Same);
					}
				}
			}
		}
	}
	for (const int32 Count : Kinds)
	{
		TestTrue(FString::Printf(TEXT("Every kind of place came (%d, %d, %d, %d)"), Kinds[0], Kinds[1], Kinds[2], Kinds[3]), Count > 0);
	}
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

// The editor hides a wall material that a packaged game cannot draw.
bool FBFArenaWallMaterialTest::RunTest(const FString& Parameters)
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
	return true;
}

void BFTestArenaBoundary::CheckMap(FAutomationTestBase& Test, UWorld& World)
{
	using namespace BFArenaBoundaryTestData;

	const UBFArenaBoundarySettings* SavedSettings = LoadObject<UBFArenaBoundarySettings>(nullptr, SettingsPath);
	if (!Test.TestNotNull(TEXT("The boundary's settings load"), SavedSettings))
	{
		return;
	}
	TArray<ABFArenaBoundary*> Boundaries;
	for (TActorIterator<ABFArenaBoundary> It(&World); It; ++It)
	{
		Boundaries.Add(*It);
	}
	if (!Test.TestEqual(TEXT("The map has one boundary"), Boundaries.Num(), 1) || !Test.TestTrue(TEXT("The boundary uses the arena's settings"), Boundaries[0]->GetSettings() == SavedSettings))
	{
		return;
	}
	const ABFArenaBoundary* Boundary = Boundaries[0];
	const int32 Segments = SavedSettings->WallSegments;

	TInlineComponentArray<UInstancedStaticMeshComponent*> Rings(Boundary);
	Test.TestEqual(TEXT("The boundary has the curb, the wall and the two hidden rings"), Rings.Num(), 4);
	for (const UInstancedStaticMeshComponent* Ring : Rings)
	{
		Test.TestEqual(FString::Printf(TEXT("The ring %s stands in the running game"), *Ring->GetName()), Ring->GetInstanceCount(), Segments);
	}

	const auto TestInside = [&Test, &World, Boundary, Segments](const TCHAR* Name, const AActor* Actor, const UCapsuleComponent* Capsule, ECollisionChannel Bounds, float RingRadius)
	{
		if (!Test.TestNotNull(FString::Printf(TEXT("The map has the %s"), Name), Actor) || !Test.TestNotNull(FString::Printf(TEXT("The %s has a capsule"), Name), Capsule))
		{
			return;
		}
		const float InnerDistance = BFArenaBoundaryRules::GetRingInnerDistance(RingRadius, Segments);
		const float Reach = FVector::Dist2D(Actor->GetActorLocation(), Boundary->GetActorLocation()) + Capsule->GetScaledCapsuleRadius();
		Test.TestTrue(FString::Printf(TEXT("The %s stands inside its ring (%.0f of %.0f cm)"), Name, Reach, InnerDistance), Reach < InnerDistance);
		TArray<FOverlapResult> Overlaps;
		World.OverlapMultiByObjectType(Overlaps, Actor->GetActorLocation(), FQuat::Identity, FCollisionObjectQueryParams(Bounds), Capsule->GetCollisionShape());
		Test.TestEqual(FString::Printf(TEXT("The %s does not touch its ring"), Name), Overlaps.Num(), 0);
	};
	TActorIterator<APlayerStart> PlayerStart(&World);
	TestInside(TEXT("player start"), PlayerStart ? *PlayerStart : nullptr, PlayerStart ? PlayerStart->GetCapsuleComponent() : nullptr,
		BFCollisionChannels::PlayerBounds, SavedSettings->Radius);
	TActorIterator<ABFBossCharacter> Dragon(&World);
	TestInside(TEXT("dragon"), Dragon ? *Dragon : nullptr, Dragon ? Dragon->GetCapsuleComponent() : nullptr,
		BFCollisionChannels::BossBounds, SavedSettings->Radius - SavedSettings->BossMargin);

	// A blueprint that saved its own responses would drop the ones of the class.
	const ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(World.GetFirstPlayerController()->GetPawn());
	if (Test.TestNotNull(TEXT("The player's character"), Player) && Dragon)
	{
		Test.TestTrue(TEXT("The player is stopped at the curb"), Player->GetCapsuleComponent()->GetCollisionResponseToChannel(BFCollisionChannels::PlayerBounds) == ECR_Block);
		Test.TestTrue(TEXT("The player walks through the boss's ring"), Player->GetCapsuleComponent()->GetCollisionResponseToChannel(BFCollisionChannels::BossBounds) == ECR_Ignore);
		Test.TestTrue(TEXT("The dragon is stopped at its ring"), Dragon->GetCapsuleComponent()->GetCollisionResponseToChannel(BFCollisionChannels::BossBounds) == ECR_Block);
	}
}

#endif
