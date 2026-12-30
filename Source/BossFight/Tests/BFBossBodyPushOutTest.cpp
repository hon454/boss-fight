#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "Algo/Count.h"
#include "AbilitySystem/BFAnimNotifyState_HitWindow.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFAnimNotifyState_BossNoPush.h"
#include "Boss/BFBossBodyPushOutComponent.h"
#include "Boss/BFBossBodyPushOutRules.h"
#include "Boss/BFBossBodyPushOutSettings.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFCollisionChannels.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Combat/BFHitSweepComponent.h"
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossBodyPushKeepsDirectionTest, "BossFight.Dragon.BodyPushOut.PushDoesNotTurnBack",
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossNoPushRulesTest, "BossFight.Dragon.BodyPushOut.NoPush.Rules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossNoPushPartsTest, "BossFight.Dragon.BodyPushOut.NoPush.OnlyTheChosenParts",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossNoPushBonesTest, "BossFight.Dragon.BodyPushOut.NoPush.TheBonesOfAWindow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossNoPushNextPartTest, "BossFight.Dragon.BodyPushOut.NoPush.TheNextPartStillStops",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossNoPushBlocksTest, "BossFight.Dragon.BodyPushOut.NoPush.StillBlocks",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossNoPushEndTest, "BossFight.Dragon.BodyPushOut.NoPush.PushesAgain",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossNoPushInHitWindowTest, "BossFight.Dragon.BodyPushOut.NoPush.ClosesInAHitWindow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossNoPushFramesTest, "BossFight.Dragon.BodyPushOut.NoPush.UnevenFrames",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossNoPushOthersTest, "BossFight.Dragon.BodyPushOut.NoPush.OtherPartsPushTheSame",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossNoPushSwordTest, "BossFight.Dragon.BodyPushOut.NoPush.SwordHitsOnce",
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

bool FBFBossBodyPushKeepsDirectionTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutRules;
	using namespace BFBossBodyPushOutTestData;

	// Two legs that turn with the dragon overlap the player at once, and each frame the other one is the faster.
	const FBFPushAroundParams Params{ Separation, MaxIterations, 5.f, 400.f };
	constexpr float MaxStep = 30.f;
	constexpr int32 Frames = 12;
	const auto CountTurns = [&Params](bool bKeep, float& OutDepth)
	{
		FVector Walker(0.f, 10.f, 88.f);
		FVector Held = FVector::ZeroVector;
		FVector Previous = FVector::ZeroVector;
		EBFPushExit Exit = EBFPushExit::None;
		int32 Turns = 0;
		TArray<FBFPushBody> Legs;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			const float Faster = Frame % 2 == 0 ? 8.f : 6.f;
			Legs = { Moving(FVector(-30.f, 0.f, 0.f), FVector(-30.f, 0.f, 300.f), 60.f, FVector(Faster, 0.f, 0.f)),
				Moving(FVector(30.f, 0.f, 0.f), FVector(30.f, 0.f, 300.f), 60.f, FVector(Faster - 14.f, 0.f, 0.f)) };
			FVector Push = ResolvePushAroundMotion(Legs, Player(Walker), Params, Exit);
			if (bKeep)
			{
				Push = KeepPushFromTurningBack(Legs, Player(Walker), Params, Push, Held);
			}
			Push = Push.GetClampedToMaxSize(MaxStep);
			Turns += FVector::DotProduct(Push, Previous) < 0.f;
			Previous = Push.IsNearlyZero() ? Previous : Push;
			Walker += Push;
		}
		OutDepth = FMath::Max(PenetrationDepth(Legs[0], Player(Walker)), PenetrationDepth(Legs[1], Player(Walker)));
		return Turns;
	};
	float Depth = 0.f;
	TestTrue(TEXT("Seen along the faster leg alone, the push turns back in this setup"), CountTurns(false, Depth) > 1);
	TestEqual(TEXT("The kept push does not turn back"), CountTurns(true, Depth), 0);
	TestEqual(TEXT("The kept push leaves both legs"), Depth, 0.f);

	const FBFPushBody Leg = Moving(FVector(0.f, 0.f, 0.f), FVector(0.f, 0.f, 300.f), 40.f, FVector(40.f, 0.f, 0.f));
	const FBFPushCapsule Before = Player(FVector(50.f, 0.f, 88.f));
	const FVector Behind(-125.f, 0.f, 0.f);
	FVector Ahead = FVector::ForwardVector;
	const FVector Beside = KeepPushFromTurningBack({ Leg }, Before, Params, Behind, Ahead);
	TestEqual(TEXT("The push does not go on ahead of a moving leg"), Beside.X, 0.0, double(Tolerance));
	TestEqual(TEXT("The push beside the leg leaves it"), PenetrationDepth(Leg, Player(Before.Center + Beside)), 0.f);
	FVector HalfAhead = FVector(0.3f, 1.f, 0.f).GetSafeNormal();
	const FVector Cleared = KeepPushFromTurningBack({ Leg }, Before, Params, FVector(-10.f, -60.f, 0.f), HalfAhead);
	TestTrue(TEXT("The part of the kept push that is ahead of the leg is dropped"), FMath::IsNearlyZero(Cleared.X, double(Tolerance)) && Cleared.Y > 0.f);
	const FBFPushBody SlowLeg = Moving(Leg.Start, Leg.End, Leg.Radius, FVector(0.f, 4.f, 0.f));
	const FBFPushBody StillLeg = Moving(Leg.Start, Leg.End, Leg.Radius, FVector::ZeroVector);
	for (const FBFPushBody& Body : { SlowLeg, StillLeg })
	{
		FVector HeldAcross = FVector::ForwardVector;
		const FVector Kept = KeepPushFromTurningBack({ Body }, Before, Params, Behind, HeldAcross);
		const FString What = Body.StartMotion.IsZero() ? TEXT("still") : TEXT("slow");
		TestTrue(*FString::Printf(TEXT("A %s body goes on pushing the way that was held"), *What), !Kept.ContainsNaN() && Kept.X > 0.f && FMath::IsNearlyZero(Kept.Y, double(Tolerance)));
		TestEqual(*FString::Printf(TEXT("The kept push leaves a %s body"), *What), PenetrationDepth(Body, Player(Before.Center + Kept)), 0.f);
		TestTrue(*FString::Printf(TEXT("A %s body keeps the direction held"), *What), HeldAcross.Equals(FVector::ForwardVector, Tolerance));
	}
	const FBFPushAroundParams Short{ Separation, MaxIterations, 5.f, 10.f };
	FVector Side = FVector::RightVector;
	const FVector OtherSide(0.f, -56.f, 0.f);
	TestTrue(TEXT("The push does not go on beyond the longest detour"), KeepPushFromTurningBack({ Leg }, Before, Short, OtherSide, Side).Equals(OtherSide, Tolerance));
	TestTrue(TEXT("The new direction is held from then on"), Side.Equals(-FVector::RightVector, Tolerance));

	// A dragon that rocks back and forth turns the motion of its foreleg round every frame.
	FBFTestWorld World;
	ABFBossCharacter* Dragon = SpawnBlueprint<ABFBossCharacter>(World.Get(), DragonClassPath);
	ABFPlayerCharacter* Pushed = SpawnBlueprint<ABFPlayerCharacter>(World.Get(), PlayerClassPath, FTransform(FVector(5000.f, 0.f, 0.f)));
	if (!TestNotNull(TEXT("Dragon spawns"), Dragon) || !TestNotNull(TEXT("Player spawns"), Pushed))
	{
		return false;
	}
	constexpr float Seconds = 1.f / 60.f;
	UBFBossBodyPushOutComponent* PushOut = Dragon->GetBodyPushOut();
	UBFBossBodyPushOutSettings* Settings = DuplicateObject<UBFBossBodyPushOutSettings>(PushOut->Settings, GetTransientPackage());
	Settings->MaxPushSpeed = 600.f;
	PushOut->Settings = Settings;
	++GFrameCounter;
	World.Get()->Tick(LEVELTICK_All, Seconds);
	TArray<FBFPushBody> Bodies;
	PushOut->GetBlockingBodies(Bodies);
	const FBFPushBody* Foreleg = Bodies.FindByPredicate([](const FBFPushBody& Body) { return Body.BoneName == ForelegBone; });
	if (!TestNotNull(TEXT("The foreleg blocks"), Foreleg))
	{
		return false;
	}
	Pushed->SetActorLocation((Foreleg->Start + Foreleg->End) * 0.5f + FVector(5.f, 5.f, 0.f));
	PushOut->PushOut(*Pushed, Seconds);
	FVector Last = FVector::ZeroVector;
	int32 Pushes = 0;
	int32 Reversals = 0;
	for (int32 Index = 0; Index < 6; ++Index)
	{
		Dragon->SetActorLocation(Dragon->GetActorLocation() + FVector(Index % 2 == 0 ? 8.f : -8.f, 0.f, 0.f));
		const FVector From = Pushed->GetActorLocation();
		PushOut->PushOut(*Pushed, Seconds);
		const FVector Move = Pushed->GetActorLocation() - From;
		Pushes += !Move.IsNearlyZero();
		Reversals += FVector::DotProduct(Move, Last) < 0.f;
		Last = Move.IsNearlyZero() ? Last : Move;
	}
	TestTrue(TEXT("The rocking dragon keeps pushing the player"), Pushes >= 3);
	TestEqual(TEXT("The component keeps the push from turning back"), Reversals, 0);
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

namespace BFBossBodyPushOutTestData
{
	const TCHAR* StandClipPath = TEXT("/Game/_ThirdParty/UltimateDragonBoss/Animations/AS_Dragon_BattleReady.AS_Dragon_BattleReady");
	const TArray<FName> HeadBones = { TEXT("Neck_01"), TEXT("Neck_02"), TEXT("Neck_03"), TEXT("Head"), TEXT("Jaw") };
	const TArray<FName> ForelegBones = { TEXT("Upperarm_l"), TEXT("Lowerarm_l"), TEXT("Hand_l"), TEXT("Carpals_l"), TEXT("Middle_01_l"), TEXT("Index_01_l"), TEXT("Thumb_01_l") };
	// The bones that a window names for those parts.
	const TArray<FName> HeadRoot = { TEXT("Neck_01") };
	const TArray<FName> ForelegRoot = { TEXT("Upperarm_l") };
	const FName HeadMiddle(TEXT("Jaw"));
	const FVector Elsewhere(5000.f, 0.f, 0.f);

	struct FWindow
	{
		float Start = 0.f;
		float End = 0.f;
		// Without bones it is a hit window.
		TArray<FName> Bones;
	};

	// The first pose of the standing clip in the dragon's slot, with the windows in it. The clip runs a hundred times slower than the montage, so the bodies stay in place.
	UAnimMontage* MakeMontage(TConstArrayView<FWindow> Windows)
	{
		UAnimSequenceBase* Clip = LoadObject<UAnimSequenceBase>(nullptr, StandClipPath);
		UAnimMontage* Montage = Clip ? UAnimMontage::CreateSlotAnimationAsDynamicMontage(Clip, TEXT("DefaultSlot"), 0.1f, 0.1f) : nullptr;
		if (!Montage)
		{
			return nullptr;
		}
		FAnimSegment& Segment = Montage->SlotAnimTracks[0].AnimTrack.AnimSegments[0];
		Segment.AnimPlayRate = 0.01f;
		Segment.AnimEndTime = Segment.AnimStartTime + (Segment.AnimEndTime - Segment.AnimStartTime) * Segment.AnimPlayRate;
		Montage->AnimNotifyTracks.Add(FAnimNotifyTrack(TEXT("1"), FLinearColor::White));
		for (const FWindow& Window : Windows)
		{
			FAnimNotifyEvent& Event = Montage->Notifies.AddDefaulted_GetRef();
			if (Window.Bones.IsEmpty())
			{
				Event.NotifyStateClass = NewObject<UBFAnimNotifyState_HitWindow>(Montage);
			}
			else
			{
				UBFAnimNotifyState_BossNoPush* NoPush = NewObject<UBFAnimNotifyState_BossNoPush>(Montage);
				NoPush->Bones = Window.Bones;
				Event.NotifyStateClass = NoPush;
			}
			Event.Link(Montage, Window.Start);
			Event.SetDuration(Window.End - Window.Start);
			Event.EndLink.Link(Montage, Window.End);
		}
		Montage->RefreshCacheData();
		return Montage;
	}

	// Nobody possesses the player, so the test calls the push. It comes after the dragon's pose and before the player's own movement, as in the game.
	struct FNoPushScene
	{
		static constexpr float Frame = 1.f / 60.f;

		FBFTestWorld World;
		ABFBossCharacter* Dragon = nullptr;
		ABFPlayerCharacter* Player = nullptr;
		UBFBossBodyPushOutComponent* PushOut = nullptr;
		UAnimMontage* Montage = nullptr;

		bool Spawn(FAutomationTestBase& Test)
		{
			Dragon = SpawnBlueprint<ABFBossCharacter>(World.Get(), DragonClassPath);
			Player = SpawnBlueprint<ABFPlayerCharacter>(World.Get(), PlayerClassPath, FTransform(Elsewhere));
			if (!Test.TestNotNull(TEXT("Dragon spawns"), Dragon) || !Test.TestNotNull(TEXT("Player spawns"), Player))
			{
				return false;
			}
			PushOut = Dragon->GetBodyPushOut();
			Player->GetCharacterMovement()->bRunPhysicsWithNoController = true;
			Player->GetCharacterMovement()->SetComponentTickEnabled(false);
			Pose();
			return true;
		}

		bool Play(FAutomationTestBase& Test, TConstArrayView<FWindow> Windows)
		{
			Montage = MakeMontage(Windows);
			return Test.TestTrue(TEXT("The montage plays"), Montage && Dragon->GetMesh()->GetAnimInstance()->Montage_Play(Montage) > 1.6f);
		}

		void Pose()
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, Frame);
		}

		float Push() { return PushOut->PushOut(*Player, Frame); }

		float Tick()
		{
			Pose();
			const float Moved = Push();
			UCharacterMovementComponent* Movement = Player->GetCharacterMovement();
			Movement->TickComponent(Frame, LEVELTICK_All, &Movement->PrimaryComponentTick);
			return Moved;
		}

		void PlayTo(float Position)
		{
			const UAnimInstance* AnimInstance = Dragon->GetMesh()->GetAnimInstance();
			while (AnimInstance->Montage_IsPlaying(Montage) && AnimInstance->Montage_GetPosition(Montage) < Position)
			{
				Tick();
			}
		}

		TArray<FBFPushBody> GetBodies() const
		{
			TArray<FBFPushBody> Bodies;
			PushOut->GetBlockingBodies(Bodies);
			return Bodies;
		}

		FVector GetMiddle(FName Bone) const
		{
			const TArray<FBFPushBody> Bodies = GetBodies();
			const FBFPushBody* Body = Bodies.FindByPredicate([Bone](const FBFPushBody& Candidate) { return Candidate.BoneName == Bone; });
			return Body ? (Body->Start + Body->End) * 0.5f : FVector::ZeroVector;
		}

		bool IsOnlyIn(TConstArrayView<FName> Bones) const
		{
			const TArray<FBFPushBody> Bodies = GetBodies();
			return DeepestPenetration(Bodies, *Player) > 0.f
				&& DeepestPenetration(Bodies.FilterByPredicate([Bones](const FBFPushBody& Body) { return !Bones.Contains(Body.BoneName); }), *Player) == 0.f;
		}

		// How far one frame pushes a player who stands in the body.
		float PushFrom(FName Bone)
		{
			Player->SetActorLocation(GetMiddle(Bone));
			const float Moved = Push();
			Player->SetActorLocation(Elsewhere);
			Push();
			return Moved;
		}
	};
}

bool FBFBossNoPushRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutRules;
	using namespace BFBossBodyPushOutTestData;

	const FBFPushBody Bodies[] = { { FVector::ZeroVector, FVector(0.f, 0.f, 300.f), 40.f, TEXT("Head") }, { FVector(500.f, 0.f, 0.f), FVector(500.f, 0.f, 300.f), 40.f, TEXT("Hand") } };
	const FBFPushCapsule InHead = Player(FVector(50.f, 0.f, 88.f));
	const FBFPushCapsule InHand = Player(FVector(450.f, 0.f, 88.f));
	const FBFPushCapsule Clear = Player(FVector(250.f, 0.f, 88.f));
	const FBFNoPushWindow Open{ {}, { TEXT("Head") }, {} };
	const FBFNoPushWindow Closed{ {}, { TEXT("Head") }, 3 };
	for (const int32 Serial : { 3, 4 })
	{
		TestTrue(TEXT("An open window stays, whoever stands where"), KeepsNoPushWindow(Open, Bodies, Clear, Serial) && KeepsNoPushWindow(Open, Bodies, InHead, Serial));
		TestFalse(TEXT("A closed window ends when the player is clear"), KeepsNoPushWindow(Closed, Bodies, Clear, Serial));
		TestFalse(TEXT("A body of no window does not keep a closed one"), KeepsNoPushWindow(Closed, Bodies, InHand, Serial));
	}
	TestTrue(TEXT("A closed window stays while its body is over the player"), KeepsNoPushWindow(Closed, Bodies, InHead, 3));
	TestFalse(TEXT("The next hit window ends it"), KeepsNoPushWindow(Closed, Bodies, InHead, 4));

	const auto CountPushing = [&Bodies](TConstArrayView<FBFNoPushWindow> Windows) { return static_cast<int32>(Algo::CountIf(Bodies, [Windows](const FBFPushBody& Body) { return !IsInNoPushWindow(Body, Windows); })); };
	const FBFNoPushWindow Hand{ {}, { TEXT("Hand") }, {} };
	TestEqual(TEXT("Without a window every body pushes"), CountPushing({}), 2);
	TestEqual(TEXT("A window takes out its own body"), CountPushing({ Open }), 1);
	TestEqual(TEXT("Two windows take out the bodies of both"), CountPushing({ Open, Hand }), 0);

	const auto Keeps = [&Bodies](const FBFPushCapsule& Capsule, const FVector& Walked) { return Walked + TakeBackWalkInto(Bodies, Capsule, Walked); };
	TestTrue(TEXT("A walk further into the body is taken back"), Keeps(InHead, FVector(-7.f, 0.f, 0.f)).IsNearlyZero(0.01));
	TestTrue(TEXT("A walk along it stays"), Keeps(InHead, FVector(-7.f, 5.f, 0.f)).Equals(FVector(0.f, 5.f, 0.f), 0.01));
	TestTrue(TEXT("A walk out of it stays"), Keeps(InHead, FVector(7.f, 5.f, 0.f)).Equals(FVector(7.f, 5.f, 0.f), 0.01));
	TestTrue(TEXT("A walk clear of every body stays"), Keeps(Clear, FVector(-7.f, 0.f, 0.f)).Equals(FVector(-7.f, 0.f, 0.f), 0.01));
	const FBFPushBody Jaw{ FVector(14.6f, -35.4f, 0.f), FVector(14.6f, -35.4f, 300.f), 40.f, TEXT("Jaw") };
	for (const TArray<FBFPushBody>& Corner : { TArray<FBFPushBody>{ Bodies[0], Jaw }, TArray<FBFPushBody>{ Jaw, Bodies[0] } })
	{
		for (float Yaw = 0.f; Yaw < 360.f; Yaw += 10.f)
		{
			const FVector Walked = FRotator(0.f, Yaw, 0.f).Vector() * 10.f;
			const FVector Back = TakeBackWalkInto(Corner, InHead, Walked);
			const bool bFurtherIn = Corner.ContainsByPredicate([&](const FBFPushBody& Body) { return FVector::DotProduct(Walked + Back, HorizontalPush(Body, InHead, 0.f)) < -0.01; });
			TestFalse(FString::Printf(TEXT("Between two bodies a walk towards %.0f goes into neither, %s first"), Yaw, *Corner[0].BoneName.ToString()), bFurtherIn);
			TestTrue(TEXT("He goes back no further than he walked"), Back.Size() <= 10.01);
		}
	}

	const FBFPushBody Slow = Moving(FVector::ZeroVector, FVector(0.f, 0.f, 300.f), 40.f, FVector(1.f, 0.f, 0.f));
	const FBFPushBody Fast = Moving(FVector(60.f, 0.f, 0.f), FVector(60.f, 0.f, 300.f), 30.f, FVector(20.f, 0.f, 0.f));
	const TArray<FBFPushBody> Both = { Slow, Fast };
	const FBFPushCapsule DeeperInSlow = Player(FVector(20.f, 0.f, 88.f));
	TestTrue(TEXT("The fast body is the one that pushes"), FindPushingBody(Both, DeeperInSlow, 5.f) == &Both[1]);
	TestTrue(TEXT("Among slow bodies it is the deepest"), FindPushingBody(Both, DeeperInSlow, 50.f) == &Both[0]);
	TestTrue(TEXT("Nobody pushes a player who is clear"), FindPushingBody(Both, Clear, 5.f) == nullptr);
	return true;
}

bool FBFBossNoPushPartsTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	FNoPushScene Scene;
	if (!Scene.Spawn(*this) || !Scene.Play(*this, { { 0.3f, 0.8f, HeadRoot }, { 0.6f, 1.1f, ForelegRoot } }))
	{
		return false;
	}
	struct FMoment
	{
		float Position;
		bool bHeadPushes;
		bool bForelegPushes;
	};
	for (const FMoment& Moment : { FMoment{ 0.15f, true, true }, FMoment{ 0.45f, false, true }, FMoment{ 0.7f, false, false }, FMoment{ 0.95f, true, false }, FMoment{ 1.25f, true, true } })
	{
		Scene.PlayTo(Moment.Position);
		TestEqual(FString::Printf(TEXT("The head pushes at %.2f s"), Moment.Position), Scene.PushFrom(HeadMiddle) > 0.f, Moment.bHeadPushes);
		TestEqual(FString::Printf(TEXT("The foreleg pushes at %.2f s"), Moment.Position), Scene.PushFrom(ForelegBone) > 0.f, Moment.bForelegPushes);
	}

	UAnimInstance* AnimInstance = Scene.Dragon->GetMesh()->GetAnimInstance();
	for (const bool bByOther : { false, true })
	{
		const FString How = bByOther ? TEXT("another montage") : TEXT("a stop");
		if (!Scene.Play(*this, { { 0.2f, 1.5f, HeadRoot } }))
		{
			return false;
		}
		Scene.PlayTo(0.4f);
		TestEqual(*FString::Printf(TEXT("The window is open before %s"), *How), Scene.PushFrom(HeadMiddle), 0.f);
		if (bByOther)
		{
			AnimInstance->Montage_Play(MakeMontage({}));
		}
		else
		{
			AnimInstance->Montage_Stop(0.1f, Scene.Montage);
		}
		for (int32 Step = 0; Step < 12; ++Step)
		{
			Scene.Tick();
		}
		TestTrue(*FString::Printf(TEXT("After %s the head pushes again"), *How), Scene.PushFrom(HeadMiddle) > 0.f);
	}
	return true;
}

bool FBFBossNoPushBonesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	const UAnimMontage* Montage = MakeMontage({ { 0.1f, 0.2f, HeadRoot } });
	UAnimNotifyState* Notify = Montage ? Montage->Notifies[0].NotifyStateClass.Get() : nullptr;
	if (!TestNotNull(TEXT("The montage has the notify"), Notify))
	{
		return false;
	}
	UFunction* Options = Notify->FindFunction(*UBFAnimNotifyState_BossNoPush::StaticClass()->FindPropertyByName(TEXT("Bones"))->GetMetaData(TEXT("GetOptions")));
	if (!TestNotNull(TEXT("The details panel has a list of bones to pick from"), Options))
	{
		return false;
	}
	TArray<FName> Offered;
	Notify->ProcessEvent(Options, &Offered);
	for (const FName Bone : { HeadRoot[0], ForelegRoot[0], HeadMiddle, ForelegBone })
	{
		TestTrue(*FString::Printf(TEXT("The list has %s"), *Bone.ToString()), Offered.Contains(Bone));
	}

	struct FChoice
	{
		FName Chosen;
		FName StoodIn;
		bool bPushes;
	};
	for (const FChoice& Choice : { FChoice{ TEXT("Lowerarm_l"), TEXT("Middle_01_l"), false }, FChoice{ TEXT("Lowerarm_r"), TEXT("Lowerarm_r"), false }, FChoice{ TEXT("Hand_l"), TEXT("Lowerarm_l"), true }, FChoice{ TEXT("Hand_r"), TEXT("Middle_01_l"), true } })
	{
		FNoPushScene Scene;
		if (!Scene.Spawn(*this) || !Scene.Play(*this, { { 0.1f, 1.f, { Choice.Chosen } } }))
		{
			return false;
		}
		Scene.PlayTo(0.3f);
		TestEqual(FString::Printf(TEXT("With %s chosen, %s pushes"), *Choice.Chosen.ToString(), *Choice.StoodIn.ToString()), Scene.PushFrom(Choice.StoodIn) > 0.f, Choice.bPushes);
	}

	AddExpectedMessage(TEXT("no-push bone NoSuchBone"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	FNoPushScene Scene;
	if (!Scene.Spawn(*this) || !Scene.Play(*this, { { 0.1f, 1.f, { TEXT("NoSuchBone"), HeadRoot[0] } } }))
	{
		return false;
	}
	Scene.PlayTo(0.3f);
	TestEqual(TEXT("The other bone of that window still counts"), Scene.PushFrom(HeadMiddle), 0.f);
	return true;
}

bool FBFBossNoPushNextPartTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	// The player's movement ignores the whole dragon while a part is over him. Then only the push stops him at the next part.
	FNoPushScene Scene;
	if (!Scene.Spawn(*this))
	{
		return false;
	}
	const TArray<FName> Lower = { TEXT("Lowerarm_l"), TEXT("Hand_l"), TEXT("Carpals_l"), TEXT("Middle_01_l"), TEXT("Index_01_l"), TEXT("Thumb_01_l") };
	if (!Scene.Play(*this, { { 0.f, 3.f, { Lower[0] } } }))
	{
		return false;
	}
	Scene.PlayTo(0.15f);
	Scene.Player->SetActorLocation(Scene.GetMiddle(TEXT("Lowerarm_l")) - FVector(0.f, 45.f, 0.f));
	if (!TestTrue(TEXT("The floor spawns"), Scene.World.StandOnFloor(*Scene.Player)) || !TestTrue(TEXT("The player stands in the lower leg and in nothing else"), Scene.IsOnlyIn(Lower)))
	{
		return false;
	}
	const FVector Start = Scene.Player->GetActorLocation();
	const FVector UpTheLeg = (Scene.GetMiddle(TEXT("Upperarm_l")) - Scene.GetMiddle(Lower[0])).GetSafeNormal2D();
	float Deepest = 0.f;
	int32 FramesInBoth = 0;
	for (int32 Step = 0; Step < 90; ++Step)
	{
		Scene.Player->AddMovementInput(UpTheLeg);
		Scene.Tick();
		const TArray<FBFPushBody> Bodies = Scene.GetBodies();
		const float InNext = DeepestPenetration(Bodies.FilterByPredicate([&Lower](const FBFPushBody& Body) { return !Lower.Contains(Body.BoneName); }), *Scene.Player);
		const float InLower = DeepestPenetration(Bodies.FilterByPredicate([&Lower](const FBFPushBody& Body) { return Lower.Contains(Body.BoneName); }), *Scene.Player);
		Deepest = FMath::Max(Deepest, InNext);
		FramesInBoth += InNext > 0.f && InLower > 0.f;
	}
	const float FrameOfWalk = Scene.Player->GetCharacterMovement()->GetMaxSpeed() * FNoPushScene::Frame;
	const double Walked = (Scene.Player->GetActorLocation() - Start).Dot(UpTheLeg);
	AddInfo(FString::Printf(TEXT("walked %.0f cm up the leg, %.1f cm into the next part at most, %.1f cm a frame, %d frames in both"), Walked, Deepest, FrameOfWalk, FramesInBoth));
	TestTrue(TEXT("The player reaches the next part while the lower leg is over him"), FramesInBoth > 0);
	TestTrue(FString::Printf(TEXT("He gets no deeper into it than a frame of his walk (%.1f of %.1f cm)"), Deepest, FrameOfWalk), Deepest <= FrameOfWalk + 1.f);
	return true;
}

bool FBFBossNoPushBlocksTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	constexpr double MostLift = 2.0;
	constexpr double WalkFrom = 250.0;
	struct FPart
	{
		const TCHAR* Name;
		FName Middle;
		TArray<FName> Root;
		FVector Side;
	};
	for (const FPart& Part : { FPart{ TEXT("head"), HeadMiddle, HeadRoot, FVector::RightVector }, FPart{ TEXT("foreleg"), ForelegBone, ForelegRoot, FVector::RightVector * -1.f } })
	{
		FVector Stopped[2];
		double Carried[2] = {};
		for (const bool bWindow : { false, true })
		{
			const FString Label = FString::Printf(TEXT("The %s %s a window"), Part.Name, bWindow ? TEXT("in") : TEXT("without"));
			FNoPushScene Scene;
			if (!Scene.Spawn(*this))
			{
				return false;
			}
			const TArray<FWindow> Windows = bWindow ? TArray<FWindow>{ { 0.02f, 3.f, Part.Root } } : TArray<FWindow>();
			if (!Scene.Play(*this, Windows))
			{
				return false;
			}
			Scene.PlayTo(0.15f);
			const FVector Middle = Scene.GetMiddle(Part.Middle);
			Scene.Player->SetActorLocation(Middle + Part.Side * WalkFrom);
			if (!TestTrue(TEXT("The floor spawns"), Scene.World.StandOnFloor(*Scene.Player)))
			{
				return false;
			}
			for (int32 Step = 0; Step < 5; ++Step)
			{
				Scene.Tick();
			}
			const double Ground = Scene.Player->GetActorLocation().Z;
			double Lift = 0.0;
			float Deepest = 0.f;
			for (int32 Step = 0; Step < 60; ++Step)
			{
				Scene.Player->AddMovementInput(-Part.Side);
				Scene.Tick();
				Lift = FMath::Max(Lift, FMath::Abs(Scene.Player->GetActorLocation().Z - Ground));
				Deepest = FMath::Max(Deepest, DeepestPenetration(Scene.GetBodies(), *Scene.Player));
			}
			for (int32 Step = 0; Step < 20; ++Step)
			{
				Scene.Tick();
			}
			Stopped[bWindow] = Scene.Player->GetActorLocation();
			const float FrameOfWalk = Scene.Player->GetCharacterMovement()->GetMaxSpeed() * FNoPushScene::Frame;
			TestTrue(FString::Printf(TEXT("%s stops the player who walks into it (%.1f cm deep)"), *Label, Deepest), Deepest <= FrameOfWalk + 1.f);
			TestTrue(FString::Printf(TEXT("%s keeps him on his side of the body (%.0f cm walked)"), *Label, WalkFrom - (Stopped[bWindow] - Middle).Dot(Part.Side)), (Stopped[bWindow] - Middle).Dot(Part.Side) > 0.0);

			// The part comes over the player, who stands, and stays there.
			for (int32 Step = 0; Step < 10; ++Step)
			{
				Scene.Dragon->SetActorLocation(Scene.Dragon->GetActorLocation() + Part.Side * 5.0);
				Scene.Tick();
				Lift = FMath::Max(Lift, FMath::Abs(Scene.Player->GetActorLocation().Z - Ground));
			}
			Carried[bWindow] = FVector::Dist2D(Scene.Player->GetActorLocation(), Stopped[bWindow]);
			const bool bInside = DeepestPenetration(Scene.GetBodies(), *Scene.Player) > 0.f;
			TestEqual(*FString::Printf(TEXT("%s ends over the player"), *Label), bInside, bWindow);
			const float Covered = DeepestPenetration(Scene.GetBodies(), *Scene.Player);
			float Further = 0.f;
			for (int32 Step = 0; Step < 30; ++Step)
			{
				Scene.Player->AddMovementInput(-Part.Side);
				Scene.Tick();
				Lift = FMath::Max(Lift, FMath::Abs(Scene.Player->GetActorLocation().Z - Ground));
				Further = FMath::Max(Further, DeepestPenetration(Scene.GetBodies(), *Scene.Player) - Covered);
			}
			TestTrue(FString::Printf(TEXT("%s lets him walk no deeper once it is over him (%.1f cm, from %.1f)"), *Label, Further, Covered), Further <= FrameOfWalk + 1.f);
			for (int32 Step = 0; Step < 60; ++Step)
			{
				Scene.Player->AddMovementInput(Part.Side);
				Scene.Tick();
				Lift = FMath::Max(Lift, FMath::Abs(Scene.Player->GetActorLocation().Z - Ground));
			}
			TestTrue(*FString::Printf(TEXT("%s lets the player walk away"), *Label), FVector::Dist2D(Scene.Player->GetActorLocation(), Stopped[bWindow]) > 100.0);
			TestTrue(FString::Printf(TEXT("%s does not lift the player (%.2f cm)"), *Label, Lift), Lift <= MostLift);
		}
		TestTrue(FString::Printf(TEXT("The window does not change where the %s stops the player (%.1f cm apart)"), Part.Name, FVector::Dist(Stopped[0], Stopped[1])), FVector::Dist(Stopped[0], Stopped[1]) < 2.0);
		TestTrue(FString::Printf(TEXT("The %s carries the player only without the window (%.0f and %.1f cm)"), Part.Name, Carried[0], Carried[1]), Carried[0] > 30.0 && Carried[1] < 2.0);
	}
	return true;
}

bool FBFBossNoPushEndTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	for (const bool bStrikesAgain : { false, true })
	{
		FNoPushScene Scene;
		if (!Scene.Spawn(*this) || !Scene.Play(*this, { { 0.1f, 0.4f, HeadRoot } }))
		{
			return false;
		}
		Scene.PlayTo(0.2f);
		Scene.Player->SetActorLocation(Scene.GetMiddle(HeadMiddle));
		TestTrue(TEXT("The player stands in the head and in nothing else"), Scene.IsOnlyIn(HeadBones));
		const auto TickInside = [&Scene](float Position)
		{
			float Most = 0.f;
			while (Scene.Dragon->GetMesh()->GetAnimInstance()->Montage_GetPosition(Scene.Montage) < Position)
			{
				Most = FMath::Max(Most, Scene.Tick());
			}
			return Most;
		};
		TestEqual(TEXT("The head does not push past the end of the window while it is over the player"), TickInside(0.9f), 0.f);

		// The next attack: a montage of its own with a hit window.
		if (!Scene.Play(*this, { { 0.3f, 0.6f } }))
		{
			return false;
		}
		TestEqual(TEXT("The wind-up of the next attack does not push either"), TickInside(0.27f), 0.f);
		if (bStrikesAgain)
		{
			const FVector Before = Scene.Player->GetActorLocation();
			TickInside(0.36f);
			TestTrue(TEXT("The next hit window is open"), Scene.Dragon->FindComponentByClass<UBFHitSweepComponent>()->IsHitWindowActive());
			TestTrue(TEXT("The head pushes again from the next hit window on"), FVector::Dist2D(Before, Scene.Player->GetActorLocation()) > 10.0);
			continue;
		}
		Scene.Player->SetActorLocation(Elsewhere);
		Scene.Push();
		TestTrue(TEXT("Once it has left the player the head pushes again"), Scene.PushFrom(HeadMiddle) > 0.f);
	}
	return true;
}

bool FBFBossNoPushInHitWindowTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	// The head's window opens and closes inside one hit window. A later hit window of the same attack follows.
	FNoPushScene Scene;
	if (!Scene.Spawn(*this) || !Scene.Play(*this, { { 0.1f, 0.9f }, { 0.2f, 0.4f, HeadRoot }, { 1.1f, 1.4f } }))
	{
		return false;
	}
	const auto IsStriking = [&Scene]() { return Scene.Dragon->FindComponentByClass<UBFHitSweepComponent>()->IsHitWindowActive(); };
	Scene.PlayTo(0.3f);
	const FVector Place = Scene.GetMiddle(HeadMiddle);
	Scene.Player->SetActorLocation(Place);
	TestTrue(TEXT("The player stands in the head and in nothing else"), Scene.IsOnlyIn(HeadBones));
	Scene.PlayTo(0.8f);
	TestTrue(TEXT("The hit window is still open"), IsStriking());
	TestTrue(TEXT("The hit window that was open already does not make the head push"), Scene.Player->GetActorLocation().Equals(Place, 0.1));
	Scene.PlayTo(1.05f);
	TestTrue(TEXT("Its end does not either"), !IsStriking() && Scene.Player->GetActorLocation().Equals(Place, 0.1));
	Scene.PlayTo(1.2f);
	TestTrue(TEXT("The next hit window of the same attack does"), IsStriking() && FVector::Dist2D(Scene.Player->GetActorLocation(), Place) > 10.0);
	return true;
}

bool FBFBossNoPushFramesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	FNoPushScene Scene;
	if (!Scene.Spawn(*this) || !Scene.Play(*this, { { 0.02f, 3.f, HeadRoot } }))
	{
		return false;
	}
	Scene.PlayTo(0.2f);
	Scene.Player->SetActorLocation(Scene.GetMiddle(HeadMiddle) + FVector(0.f, 80.f, 0.f));
	Scene.Push();
	const float Before = DeepestPenetration(Scene.GetBodies(), *Scene.Player);

	// A tenth of a second of running, then a short frame. The push speed allows 7.5 cm in that frame.
	constexpr float Walked = 45.f;
	Scene.Player->SetActorLocation(Scene.Player->GetActorLocation() - FVector(0.f, Walked, 0.f));
	const float Inside = DeepestPenetration(Scene.GetBodies(), *Scene.Player);
	const float Back = Scene.PushOut->PushOut(*Scene.Player, 1.f / 240.f);
	const float After = DeepestPenetration(Scene.GetBodies(), *Scene.Player);
	TestTrue(FString::Printf(TEXT("The walk goes further in (%.1f to %.1f cm)"), Before, Inside), Before > 0.f && Inside > Before + 20.f);
	TestTrue(FString::Printf(TEXT("A short frame takes back all of it (%.1f cm deep)"), After), After <= Before + 1.f);
	TestTrue(FString::Printf(TEXT("He goes back no further than he walked (%.1f cm)"), Back), Back <= Walked + 0.1f);
	return true;
}

bool FBFBossNoPushOthersTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	// The foreleg goes past the player while the head's window opens and closes.
	TArray<FVector> Pushes[2];
	for (const bool bWindow : { false, true })
	{
		FNoPushScene Scene;
		const TArray<FWindow> Windows = bWindow ? TArray<FWindow>{ { 0.1f, 0.2f, HeadRoot } } : TArray<FWindow>();
		if (!Scene.Spawn(*this) || !Scene.Play(*this, Windows))
		{
			return false;
		}
		const FVector Beside(30.f, 25.f, 0.f);
		for (int32 Step = 0; Step < 20; ++Step)
		{
			Scene.Dragon->SetActorLocation(Scene.Dragon->GetActorLocation() + FVector(10.f, 0.f, 0.f));
			Scene.Pose();
			const FVector From = Scene.GetMiddle(ForelegBone) + Beside;
			Scene.Player->SetActorLocation(From);
			TestTrue(TEXT("The player stands in the foreleg and in nothing else"), Scene.IsOnlyIn(ForelegBones));
			Scene.Push();
			Pushes[bWindow].Add(Scene.Player->GetActorLocation() - From);
		}
	}
	for (int32 Step = 0; Step < Pushes[0].Num(); ++Step)
	{
		TestTrue(FString::Printf(TEXT("Frame %d: the foreleg pushes %s, and %s with the head's window"), Step, *Pushes[0][Step].ToCompactString(), *Pushes[1][Step].ToCompactString()),
			Pushes[0][Step].Size() > 1.0 && Pushes[0][Step].Equals(Pushes[1][Step], 0.05));
	}
	return true;
}

bool FBFBossNoPushSwordTest::RunTest(const FString& Parameters)
{
	using namespace BFBossBodyPushOutTestData;

	FNoPushScene Scene;
	if (!Scene.Spawn(*this) || !Scene.Play(*this, { { 0.02f, 3.f, HeadRoot } }))
	{
		return false;
	}
	Scene.PlayTo(0.1f);
	Scene.Player->SetActorLocationAndRotation(Scene.GetMiddle(HeadMiddle) + FVector(60.f, 0.f, 0.f), FRotator(0.f, 180.f, 0.f));
	TestTrue(TEXT("The player stands in the head and in nothing else"), Scene.IsOnlyIn(HeadBones));

	UBFAbilitySystemComponent* PlayerASC = Scene.Player->GetBFAbilitySystemComponent();
	int32 Hits = 0;
	FName Struck;
	const FDelegateHandle Handle = PlayerASC->GenericGameplayEventCallbacks.FindOrAdd(BFGameplayTags::Event_Hit).AddLambda([&Hits, &Struck](const FGameplayEventData* Payload)
	{
		const FHitResult* Hit = Payload && Payload->TargetData.Num() > 0 && Payload->TargetData.Get(0) ? Payload->TargetData.Get(0)->GetHitResult() : nullptr;
		++Hits;
		Struck = Hit ? Hit->BoneName : NAME_None;
	});
	const auto GetHP = [&Scene]() { return Scene.Dragon->GetAbilitySystemComponent()->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()); };
	float HP = GetHP();
	int32 Losses = 0;
	PlayerASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
	PlayerASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Attack_Light);
	for (int32 Step = 0; Step < 90; ++Step)
	{
		Scene.Tick();
		Losses += GetHP() < HP;
		HP = GetHP();
	}
	PlayerASC->GenericGameplayEventCallbacks.FindOrAdd(BFGameplayTags::Event_Hit).Remove(Handle);
	TestEqual(TEXT("One swing hits the dragon once"), Hits, 1);
	TestTrue(FString::Printf(TEXT("It hits the part that does not push (%s)"), *Struck.ToString()), HeadBones.Contains(Struck));
	TestEqual(TEXT("It takes HP once"), Losses, 1);
	return true;
}

#endif
