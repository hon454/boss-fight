#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossBodyPushOutComponent.h"
#include "Boss/BFBossBodyPushOutRules.h"
#include "Boss/BFBossBodyPushOutSettings.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFCollisionChannels.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Dom/JsonObject.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossBodyPushOutRulesTest, "BossFight.Dragon.BodyPushOut.Rules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossBodyPushAroundRulesTest, "BossFight.Dragon.BodyPushOut.AroundMotionRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossBodyPushAroundTest, "BossFight.Dragon.BodyPushOut.AroundMotion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossBodyShapesTest, "BossFight.Dragon.BodyPushOut.Shapes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossBodyResponsesTest, "BossFight.Dragon.BodyPushOut.Responses",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossBodyPassThroughTest, "BossFight.Dragon.BodyPushOut.PassThrough",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossBodyPushesPlayerTest, "BossFight.Dragon.BodyPushOut.PushesPlayer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFBossBodyPushOutTestData
{
	const TCHAR* DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const TCHAR* PhysicsAssetPath = TEXT("/Game/_BossFight/Dragon/Physics/PHYS_Dragon.PHYS_Dragon");
	const FName ForelegBone(TEXT("Lowerarm_l"));
	constexpr float Separation = 0.5f;
	constexpr float Tolerance = 0.01f;
	constexpr float ShapeTolerance = 0.1f;
	constexpr int32 MaxIterations = 8;

	FBFPushCapsule Player(const FVector& Center)
	{
		return { Center, 34.f, 54.f };
	}

	template <typename ActorType>
	ActorType* SpawnBlueprint(UWorld* World, const TCHAR* ClassPath, const FTransform& Transform = FTransform::Identity)
	{
		UClass* Class = LoadClass<ActorType>(nullptr, ClassPath);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ActorType* Actor = Class ? World->SpawnActor<ActorType>(Class, Transform, Params) : nullptr;
		if (Actor)
		{
			Actor->GetCharacterMovement()->GravityScale = 0.f;
			Actor->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		}
		return Actor;
	}

	// Sweeps up into the bone's body from the open space below it.
	bool SweepReachesBody(const USkeletalMeshComponent& Mesh, FName Bone, ECollisionChannel Channel)
	{
		const FVector Center = Mesh.GetBodyInstance(Bone)->GetBodyBounds().GetCenter();
		TArray<FHitResult> Hits;
		Mesh.GetWorld()->SweepMultiByChannel(Hits, Center - FVector(0.f, 0.f, 400.f), Center, FQuat::Identity, Channel, FCollisionShape::MakeSphere(5.f));
		return Hits.ContainsByPredicate([&Mesh, Bone](const FHitResult& Hit) { return Hit.GetComponent() == &Mesh && Hit.BoneName == Bone; });
	}

	FBFPushBody Moving(const FVector& Start, const FVector& End, float Radius, const FVector& Motion)
	{
		return { Start, End, Radius, NAME_None, Motion, Motion };
	}

	float DeepestPenetration(TConstArrayView<FBFPushBody> Bodies, const ACharacter& Character)
	{
		const UCapsuleComponent* Capsule = Character.GetCapsuleComponent();
		const FBFPushCapsule Shape{ Capsule->GetComponentLocation(), Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight_WithoutHemisphere() };
		float Deepest = 0.f;
		for (const FBFPushBody& Body : Bodies)
		{
			Deepest = FMath::Max(Deepest, BFBossBodyPushOutRules::PenetrationDepth(Body, Shape));
		}
		return Deepest;
	}
}

bool FBFBossBodyPushOutRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutRules;
	using namespace BFBossBodyPushOutTestData;

	const FBFPushBody Leg{ FVector(0.f, 0.f, 0.f), FVector(0.f, 0.f, 300.f), 40.f };
	TestEqual(TEXT("Depth is the overlap of the two surfaces"), PenetrationDepth(Leg, Player(FVector(50.f, 0.f, 88.f))), 24.f, Tolerance);
	TestEqual(TEXT("Apart means no depth"), PenetrationDepth(Leg, Player(FVector(80.f, 0.f, 88.f))), 0.f);
	TestTrue(TEXT("Apart means no push"), HorizontalPush(Leg, Player(FVector(80.f, 0.f, 88.f)), Separation).IsZero());
	TestTrue(TEXT("The push leaves the leg and the separation"), HorizontalPush(Leg, Player(FVector(50.f, 0.f, 88.f)), Separation).Equals(FVector(24.5f, 0.f, 0.f), Tolerance));

	// Below the knee of a slanted or overhead body the shortest way out is down, but the push stays horizontal.
	const FBFPushBody Overhead{ FVector(0.f, -300.f, 200.f), FVector(0.f, 300.f, 200.f), 60.f };
	const FVector Under = HorizontalPush(Overhead, Player(FVector(10.f, 0.f, 88.f)), Separation);
	TestEqual(TEXT("The push never moves the player up or down"), Under.Z, 0.0);
	TestTrue(TEXT("The push leaves on the side the player is on"), Under.X > 0.f);
	TestEqual(TEXT("The push clears an overhead body"), PenetrationDepth(Overhead, Player(FVector(10.f, 0.f, 88.f) + Under)), 0.f);
	const FVector Crossed = HorizontalPush(Overhead, Player(FVector(0.f, 0.f, 180.f)), Separation);
	TestEqual(TEXT("Crossed axes push across the body"), FMath::Abs(Crossed.X), 94.5, 0.01);
	TestEqual(TEXT("Crossed axes push no further than across"), Crossed.Y, 0.0, 0.01);
	const FVector Upright = HorizontalPush(Leg, Player(FVector(0.f, 0.f, 88.f)), Separation);
	TestEqual(TEXT("Two upright axes on one line still separate"), Upright.Size(), 74.5, 0.01);

	const FBFPushBody Bodies[] = { Leg, { FVector(100.f, 0.f, 0.f), FVector(100.f, 0.f, 300.f), 30.f } };
	const FVector Between(45.f, 20.f, 88.f);
	const FVector Resolved = ResolvePush(Bodies, Player(Between), Separation, 16);
	for (const FBFPushBody& Body : Bodies)
	{
		TestTrue(TEXT("The resolved push reduces the overlap with both bodies"), PenetrationDepth(Body, Player(Between + Resolved)) < 1.f);
	}
	TestTrue(TEXT("No bodies, no push"), ResolvePush({}, Player(Between), Separation, MaxIterations).IsZero());

	TestTrue(TEXT("The speed limit shortens the push"), LimitPush(FVector(100.f, 0.f, 0.f), 1800.f, 1.f / 60.f).Equals(FVector(30.f, 0.f, 0.f), Tolerance));
	TestTrue(TEXT("The speed limit depends on the frame time"), LimitPush(FVector(100.f, 0.f, 0.f), 1800.f, 1.f / 30.f).Equals(FVector(60.f, 0.f, 0.f), Tolerance));
	TestTrue(TEXT("A short push is untouched"), LimitPush(FVector(0.f, 10.f, 0.f), 1800.f, 1.f / 60.f).Equals(FVector(0.f, 10.f, 0.f), Tolerance));
	TestTrue(TEXT("No limit keeps the whole push"), LimitPush(FVector(100.f, 0.f, 0.f), 0.f, 1.f / 60.f).Equals(FVector(100.f, 0.f, 0.f), Tolerance));
	return true;
}

bool FBFBossBodyPushAroundRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutRules;
	using namespace BFBossBodyPushOutTestData;

	const FBFPushAroundParams Params{ Separation, MaxIterations, 5.f, 400.f };
	const FVector Ahead(40.f, 0.f, 0.f);
	const FBFPushBody Leg = Moving(FVector(0.f, 0.f, 0.f), FVector(0.f, 0.f, 300.f), 40.f, Ahead);

	EBFPushExit Exit = EBFPushExit::None;
	const FBFPushCapsule RightOfLeg = Player(FVector(50.f, 20.f, 88.f));
	const FVector Aside = ResolvePushAroundMotion({ Leg }, RightOfLeg, Params, Exit);
	TestEqual(TEXT("A leg is left to the nearer side"), Exit, EBFPushExit::Right);
	TestEqual(TEXT("A side push does not go along the motion"), Aside.X, 0.0, double(Tolerance));
	TestTrue(TEXT("A side push leaves the leg"), Aside.Y > 0.f && PenetrationDepth(Leg, Player(RightOfLeg.Center + Aside)) == 0.f);

	Exit = EBFPushExit::None;
	const FVector Centre = ResolvePushAroundMotion({ Leg }, Player(FVector(50.f, 0.f, 88.f)), Params, Exit);
	TestTrue(TEXT("In the middle of the path a side is still chosen"), Exit == EBFPushExit::Left || Exit == EBFPushExit::Right);
	TestEqual(TEXT("The middle push goes to the side"), Centre.X, 0.0, double(Tolerance));

	Exit = EBFPushExit::Left;
	const FVector Kept = ResolvePushAroundMotion({ Leg }, Player(FVector(50.f, 5.f, 88.f)), Params, Exit);
	TestTrue(TEXT("The chosen side is kept when the other becomes a little nearer"), Exit == EBFPushExit::Left && Kept.Y < 0.f);

	const FBFPushBody Tail = Moving(FVector(0.f, -300.f, 100.f), FVector(0.f, 300.f, 100.f), 60.f, Ahead);
	const FBFPushCapsule BeforeTail = Player(FVector(60.f, 250.f, 88.f));
	Exit = EBFPushExit::None;
	const FVector Past = ResolvePushAroundMotion({ Tail }, Player(FVector(60.f, 0.f, 88.f)), Params, Exit);
	TestEqual(TEXT("A wide body is let past"), Exit, EBFPushExit::Behind);
	TestTrue(TEXT("Behind is against the motion"), Past.X < 0.f && FMath::IsNearlyZero(Past.Y, double(Tolerance)));
	Exit = EBFPushExit::Left;
	ResolvePushAroundMotion({ Tail }, BeforeTail, Params, Exit);
	TestEqual(TEXT("A long side way changes to behind"), Exit, EBFPushExit::Behind);
	ResolvePushAroundMotion({ Tail }, Player(FVector(60.f, 320.f, 88.f)), Params, Exit);
	TestEqual(TEXT("Behind does not change back to a side"), Exit, EBFPushExit::Behind);

	for (const FVector& Slow : { FVector::ZeroVector, FVector(4.f, 0.f, 0.f), FVector(0.f, 0.f, 40.f) })
	{
		const FBFPushBody Still = Moving(Leg.Start, Leg.End, Leg.Radius, Slow);
		Exit = EBFPushExit::None;
		TestTrue(TEXT("A body without horizontal motion pushes away from itself"),
			ResolvePushAroundMotion({ Still }, RightOfLeg, Params, Exit).Equals(ResolvePush({ Still }, RightOfLeg, Separation, MaxIterations), Tolerance));
		TestEqual(TEXT("It chooses no way around"), Exit, EBFPushExit::None);
	}
	const FBFPushAroundParams Short{ Separation, MaxIterations, 5.f, 10.f };
	Exit = EBFPushExit::None;
	TestTrue(TEXT("A detour that is too long pushes away from the body"),
		ResolvePushAroundMotion({ Leg }, RightOfLeg, Short, Exit).Equals(ResolvePush({ Leg }, RightOfLeg, Separation, MaxIterations), Tolerance));
	TestTrue(TEXT("No overlap, no push"), ResolvePushAroundMotion({ Leg }, Player(FVector(90.f, 0.f, 88.f)), Params, Exit).IsZero());

	FVector Walker(80.f, 3.f, 88.f);
	float Sideways = 0.f;
	int32 Turns = 0;
	Exit = EBFPushExit::None;
	for (int32 Frame = 0; Frame < 10; ++Frame)
	{
		const FVector Offset = Ahead * Frame;
		const FVector Push = ResolvePushAroundMotion({ Moving(Leg.Start + Offset, Leg.End + Offset, Leg.Radius, Ahead) }, Player(Walker), Params, Exit);
		Turns += Push.Y * Sideways < 0.f;
		Sideways = Push.Y != 0.f ? Push.Y : Sideways;
		Walker += Push;
	}
	TestEqual(TEXT("A passing leg never turns the player round"), Turns, 0);
	TestTrue(TEXT("A passing leg carries the player no distance ahead"), Walker.X <= 80.f + Tolerance);
	TestTrue(TEXT("A passing leg moves the player less than its own width"), FMath::Abs(Walker.Y - 3.f) < 2.f * Leg.Radius);
	return true;
}

bool FBFBossBodyPushAroundTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	constexpr float Frame = 1.f / 60.f;
	const FVector Step(40.f, 0.f, 0.f);
	float Carried[2] = {};
	for (const EBFBodyPushDirection Direction : { EBFBodyPushDirection::AwayFromBody, EBFBodyPushDirection::AroundMotion })
	{
		FBFTestWorld World;
		ABFBossCharacter* Dragon = SpawnBlueprint<ABFBossCharacter>(World.Get(), DragonClassPath);
		ABFPlayerCharacter* Player = SpawnBlueprint<ABFPlayerCharacter>(World.Get(), PlayerClassPath, FTransform(FVector(5000.f, 0.f, 0.f)));
		if (!TestNotNull(TEXT("Dragon spawns"), Dragon) || !TestNotNull(TEXT("Player spawns"), Player))
		{
			return false;
		}
		UBFBossBodyPushOutComponent* PushOut = Dragon->GetBodyPushOut();
		UBFBossBodyPushOutSettings* Settings = DuplicateObject<UBFBossBodyPushOutSettings>(PushOut->Settings, GetTransientPackage());
		Settings->PushDirection = Direction;
		Settings->bLimitPushSpeed = false;
		PushOut->Settings = Settings;
		++GFrameCounter;
		World.Get()->Tick(LEVELTICK_All, Frame);

		TArray<FBFPushBody> Bodies;
		PushOut->GetBlockingBodies(Bodies);
		const FBFPushBody* Foreleg = Bodies.FindByPredicate([](const FBFPushBody& Body) { return Body.BoneName == ForelegBone; });
		if (!TestNotNull(TEXT("The foreleg blocks"), Foreleg))
		{
			return false;
		}
		const FVector Ahead = (Foreleg->Start + Foreleg->End) * 0.5f + FVector(Foreleg->Radius + 36.f, 10.f, 0.f);
		Player->SetActorLocation(Ahead);
		PushOut->PushOut(*Player, Frame);
		const FVector Before = Player->GetActorLocation();
		for (int32 Index = 0; Index < 10; ++Index)
		{
			Dragon->SetActorLocation(Dragon->GetActorLocation() + Step);
			PushOut->PushOut(*Player, Frame);
		}
		PushOut->GetBlockingBodies(Bodies);
		TestEqual(TEXT("The player is outside every body after the dragon moved"), DeepestPenetration(Bodies, *Player), 0.f);
		TestEqual(TEXT("The push keeps the player's height"), Player->GetActorLocation().Z, Before.Z, 0.01);
		Carried[int32(Direction)] = Player->GetActorLocation().X - Before.X;
	}
	TestTrue(FString::Printf(TEXT("Around the motion carries the player less far ahead (%.0f cm, away %.0f cm)"), Carried[1], Carried[0]), Carried[1] < Carried[0] * 0.5f);
	return true;
}

bool FBFBossBodyShapesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	FString Text;
	TSharedPtr<FJsonObject> Manifest;
	const FString Path = FPaths::ProjectDir() / TEXT("SourceArt/Authoring/Dragon/dragon_bodies.json");
	if (!TestTrue(TEXT("The body manifest loads"), FFileHelper::LoadFileToString(Text, *Path)) || !TestTrue(TEXT("The body manifest parses"), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Manifest)))
	{
		return false;
	}
	const UPhysicsAsset* Asset = LoadObject<UPhysicsAsset>(nullptr, PhysicsAssetPath);
	if (!TestNotNull(TEXT("PHYS_Dragon loads"), Asset))
	{
		return false;
	}
	const double Threshold = Manifest->GetNumberField(TEXT("threshold_cm"));
	const TArray<TSharedPtr<FJsonValue>>& Bodies = Manifest->GetArrayField(TEXT("bodies"));
	TestEqual(TEXT("PHYS_Dragon has the manifest's bodies and no others"), Asset->SkeletalBodySetups.Num(), Bodies.Num());
	for (const TSharedPtr<FJsonValue>& Value : Bodies)
	{
		const TSharedPtr<FJsonObject>& Body = Value->AsObject();
		const FString Bone = Body->GetStringField(TEXT("bone"));
		TestTrue(FString::Printf(TEXT("%s stays within the threshold"), *Bone), Body->GetNumberField(TEXT("deviation")) <= Threshold);
		const int32 Index = Asset->FindBodyIndex(*Bone);
		if (!TestTrue(FString::Printf(TEXT("%s has a body"), *Bone), Index != INDEX_NONE))
		{
			continue;
		}
		const FKAggregateGeom& Geometry = Asset->SkeletalBodySetups[Index]->AggGeom;
		if (!TestTrue(FString::Printf(TEXT("%s is one capsule"), *Bone), Geometry.GetElementCount() == 1 && Geometry.SphylElems.Num() == 1))
		{
			continue;
		}
		const FKSphylElem& Capsule = Geometry.SphylElems[0];
		const TArray<TSharedPtr<FJsonValue>>& Center = Body->GetArrayField(TEXT("center"));
		const TArray<TSharedPtr<FJsonValue>>& Axis = Body->GetArrayField(TEXT("axis"));
		TestEqual(FString::Printf(TEXT("%s radius"), *Bone), double(Capsule.Radius), Body->GetNumberField(TEXT("radius")), double(ShapeTolerance));
		TestEqual(FString::Printf(TEXT("%s length"), *Bone), double(Capsule.Length), Body->GetNumberField(TEXT("length")), double(ShapeTolerance));
		TestTrue(FString::Printf(TEXT("%s centre"), *Bone), Capsule.Center.Equals(FVector(Center[0]->AsNumber(), Center[1]->AsNumber(), Center[2]->AsNumber()), ShapeTolerance));
		TestTrue(FString::Printf(TEXT("%s axis"), *Bone), Capsule.GetTransform().GetUnitAxis(EAxis::Z).Equals(FVector(Axis[0]->AsNumber(), Axis[1]->AsNumber(), Axis[2]->AsNumber()), 0.001));
	}
	for (const TCHAR* Twig : { TEXT("Wing_09_l"), TEXT("Wing_13_r"), TEXT("Fin_01"), TEXT("Eyelid_Up_l"), TEXT("Tongue_03") })
	{
		TestEqual(FString::Printf(TEXT("%s has no body"), Twig), Asset->FindBodyIndex(Twig), int32(INDEX_NONE));
	}
	return true;
}

bool FBFBossBodyResponsesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	FBFTestWorld World;
	ABFBossCharacter* Dragon = SpawnBlueprint<ABFBossCharacter>(World.Get(), DragonClassPath);
	if (!TestNotNull(TEXT("Dragon spawns"), Dragon))
	{
		return false;
	}
	const USkeletalMeshComponent* Mesh = Dragon->GetMesh();
	const UCapsuleComponent* Capsule = Dragon->GetCapsuleComponent();
	TestEqual(TEXT("The bodies block pawns"), Mesh->GetCollisionResponseToChannel(ECC_Pawn), ECR_Block);
	TestEqual(TEXT("The root capsule ignores pawns"), Capsule->GetCollisionResponseToChannel(ECC_Pawn), ECR_Ignore);
	TestEqual(TEXT("The bodies overlap HitDetection"), Mesh->GetCollisionResponseToChannel(BFCollisionChannels::HitDetection), ECR_Overlap);
	TestEqual(TEXT("The bodies ignore the camera"), Mesh->GetCollisionResponseToChannel(ECC_Camera), ECR_Ignore);
	TestEqual(TEXT("The root capsule ignores the camera"), Capsule->GetCollisionResponseToChannel(ECC_Camera), ECR_Ignore);
	TestEqual(TEXT("Nobody steps up on the dragon"), Mesh->CanCharacterStepUpOn.GetValue(), ECB_No);
	TestEqual(TEXT("Nobody walks on the dragon"), Mesh->GetWalkableSlopeOverride().GetWalkableSlopeBehavior(), WalkableSlope_Unwalkable);

	const UBFBossBodyPushOutSettings* Settings = Dragon->GetBodyPushOut()->Settings;
	if (!TestNotNull(TEXT("The dragon has push-out settings"), Settings))
	{
		return false;
	}
	TestEqual(TEXT("The settings are DA_Dragon_BodyPushOut"), Settings->GetName(), FString(TEXT("DA_Dragon_BodyPushOut")));
	TestTrue(TEXT("The dragon lets the player around a moving body"), Settings->PushDirection == EBFBodyPushDirection::AroundMotion);
	for (const FName Bone : Settings->PassThroughBones)
	{
		TestTrue(FString::Printf(TEXT("Pass-through bone %s has a body"), *Bone.ToString()), Mesh->GetBodyInstance(Bone) != nullptr);
	}
	return true;
}

bool FBFBossBodyPassThroughTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	const FName Opened(TEXT("Jaw"));
	const FName Closed(TEXT("Tail_02"));
	for (const bool bOpen : { false, true })
	{
		FBFTestWorld World;
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		ABFBossCharacter* Dragon = DragonClass ? World.Get()->SpawnActorDeferred<ABFBossCharacter>(DragonClass, FTransform::Identity, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn) : nullptr;
		if (!TestNotNull(TEXT("Dragon spawns"), Dragon))
		{
			return false;
		}
		UBFBossBodyPushOutComponent* PushOut = Dragon->GetBodyPushOut();
		UBFBossBodyPushOutSettings* Settings = DuplicateObject<UBFBossBodyPushOutSettings>(PushOut->Settings, GetTransientPackage());
		Settings->PassThroughBones = bOpen ? TArray<FName>{ Opened } : TArray<FName>();
		PushOut->Settings = Settings;
		Dragon->GetCharacterMovement()->GravityScale = 0.f;
		Dragon->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Dragon->FinishSpawning(FTransform::Identity);
		++GFrameCounter;
		World.Get()->Tick(LEVELTICK_All, 1.f / 60.f);

		const USkeletalMeshComponent& Mesh = *Dragon->GetMesh();
		TArray<FBFPushBody> Bodies;
		PushOut->GetBlockingBodies(Bodies);
		TestEqual(TEXT("An opened body does not push"), !Bodies.ContainsByPredicate([Opened](const FBFPushBody& Body) { return Body.BoneName == Opened; }), bOpen);
		TestEqual(TEXT("An opened body does not block the player"), !SweepReachesBody(Mesh, Opened, ECC_Pawn), bOpen);
		TestTrue(TEXT("Weapons still reach an opened body"), SweepReachesBody(Mesh, Opened, BFCollisionChannels::HitDetection));
		TestTrue(TEXT("The other bodies still block the player"), SweepReachesBody(Mesh, Closed, ECC_Pawn));
	}
	return true;
}

bool FBFBossBodyPushesPlayerTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	FBFTestWorld World;
	ABFBossCharacter* Dragon = SpawnBlueprint<ABFBossCharacter>(World.Get(), DragonClassPath);
	ABFPlayerCharacter* Player = SpawnBlueprint<ABFPlayerCharacter>(World.Get(), PlayerClassPath, FTransform(FVector(5000.f, 0.f, 0.f)));
	if (!TestNotNull(TEXT("Dragon spawns"), Dragon) || !TestNotNull(TEXT("Player spawns"), Player))
	{
		return false;
	}
	UBFBossBodyPushOutComponent* PushOut = Dragon->GetBodyPushOut();
	constexpr float Frame = 1.f / 60.f;
	++GFrameCounter;
	World.Get()->Tick(LEVELTICK_All, Frame);

	TArray<FBFPushBody> Bodies;
	PushOut->GetBlockingBodies(Bodies);
	const FBFPushBody* Foreleg = Bodies.FindByPredicate([](const FBFPushBody& Body) { return Body.BoneName == ForelegBone; });
	if (!TestNotNull(TEXT("The foreleg blocks"), Foreleg))
	{
		return false;
	}
	const FVector Inside = (Foreleg->Start + Foreleg->End) * 0.5f + FVector(5.f, 5.f, 0.f);
	Player->SetActorLocation(Inside);
	TestTrue(TEXT("The player starts inside the foreleg"), DeepestPenetration(Bodies, *Player) > 0.f);

	const float FirstStep = PushOut->PushOut(*Player, Frame);
	const UBFBossBodyPushOutSettings* Settings = PushOut->Settings;
	if (Settings->bLimitPushSpeed)
	{
		TestTrue(FString::Printf(TEXT("One frame moves the player no faster than the limit (%.2f cm)"), FirstStep), FirstStep <= Settings->MaxPushSpeed * Frame + Tolerance);
	}
	TestEqual(TEXT("Movement ignores the dragon exactly while the player is still inside"),
		Player->GetCapsuleComponent()->GetMoveIgnoreActors().Contains(Dragon), DeepestPenetration(Bodies, *Player) > 0.f);
	for (int32 Step = 0; Step < 30; ++Step)
	{
		PushOut->PushOut(*Player, Frame);
	}
	TestEqual(TEXT("The player ends outside every body"), DeepestPenetration(Bodies, *Player), 0.f);
	TestEqual(TEXT("The push keeps the player's height"), Player->GetActorLocation().Z, Inside.Z, 0.01);
	TestFalse(TEXT("The dragon blocks the player again"), Player->GetCapsuleComponent()->GetMoveIgnoreActors().Contains(Dragon));
	TestEqual(TEXT("A player outside is left alone"), PushOut->PushOut(*Player, Frame), 0.f);

	Player->GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Player->SetActorLocation(Inside);
	TestEqual(TEXT("A capsule that ignores pawns is not pushed"), PushOut->PushOut(*Player, Frame), 0.f);
	return true;
}

#endif
