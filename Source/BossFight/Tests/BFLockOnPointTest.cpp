#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AnimationRuntime.h"
#include "Character/BFTrainingDummy.h"
#include "Combat/BFLockOnPointSet.h"
#include "Combat/BFLockOnSettings.h"
#include "Combat/BFLockOnTargeting.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Tests/BFTestLockOnTarget.h"
#include "Tests/BFTestWorld.h"

namespace BFLockOnPointTestData
{
	const TCHAR* TrainingDummyClassPath = TEXT("/Game/_BossFight/TrainingDummy/BP_TrainingDummy.BP_TrainingDummy_C");
	const TCHAR* LockOnSettingsPath = TEXT("/Game/_BossFight/Player/Data/DA_LockOn.DA_LockOn");
	const TCHAR* DragonMeshPath = TEXT("/Game/Fab/UltimateDragonBoss/Meshes/SK_Dragon.SK_Dragon");
	const FName HeadBone(TEXT("Head"));
	const FName MissingBone(TEXT("BF_NoSuchBone"));
	constexpr float BoneTolerance = 0.1f;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnPointAssetTest, "BossFight.MovementAndCamera.LockOnPointAssets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnPointAssetTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnPointTestData;

	const UClass* DummyClass = LoadClass<ABFTrainingDummy>(nullptr, TrainingDummyClassPath);
	if (!TestNotNull(TEXT("BP_TrainingDummy loads"), DummyClass))
	{
		return false;
	}
	const ABFTrainingDummy* Dummy = GetDefault<ABFTrainingDummy>(DummyClass);
	if (!TestNotNull(TEXT("BP_TrainingDummy has a lock-on point set"), Dummy->LockOnPoints.Get()))
	{
		return false;
	}
	TestEqual(TEXT("The dummy's point set is DA_TrainingDummy_LockOnPoints"), Dummy->LockOnPoints->GetName(), FString(TEXT("DA_TrainingDummy_LockOnPoints")));
	TestEqual(TEXT("The dummy keeps one lock-on point"), Dummy->GetLockOnPoints().Num(), 1);
	if (Dummy->GetLockOnPoints().Num() == 1)
	{
		TestTrue(TEXT("The dummy's point has no bone name, so it is the actor location"), Dummy->GetLockOnPoints()[0].BoneName.IsNone());
	}

	const UBFLockOnSettings* Settings = LoadObject<UBFLockOnSettings>(nullptr, LockOnSettingsPath);
	if (!TestNotNull(TEXT("DA_LockOn loads"), Settings))
	{
		return false;
	}
	TestEqual(TEXT("Stick switch threshold is 0.7"), Settings->SwitchStickThreshold, 0.7f);
	TestEqual(TEXT("Stick re-arm threshold is 0.3"), Settings->SwitchStickRearmThreshold, 0.3f);
	TestEqual(TEXT("Mouse switch is 8 degrees of yaw"), Settings->SwitchMouseYawDegrees, 8.f);
	TestEqual(TEXT("Mouse switch window is 0.1 s"), Settings->SwitchMouseWindowSeconds, 0.1f);
	TestEqual(TEXT("Switch interval is 0.3 s"), Settings->SwitchIntervalSeconds, 0.3f);
	TestEqual(TEXT("Facing is undefined inside 100 cm horizontally"), Settings->MinFacingHorizontalDistance, 100.f);
	TestEqual(TEXT("Control yaw turns at the T3 speed"), Settings->YawTurnSpeed, 1.f);
	TestEqual(TEXT("The yaw dead zone is centred on the screen"), Settings->YawDeadZoneCenterX, 0.5f);
	TestEqual(TEXT("The close yaw dead zone is 35% each side"), Settings->YawDeadZoneCloseHalfWidth, 0.35f);
	TestEqual(TEXT("The far yaw dead zone is the framing default 0.02"), Settings->YawDeadZoneFarHalfWidth, 0.02f);
	TestEqual(TEXT("The close yaw dead zone holds within 300 cm"), Settings->YawDeadZoneCloseDistance, 300.f);
	TestEqual(TEXT("The far yaw dead zone starts at 600 cm"), Settings->YawDeadZoneFarDistance, 600.f);
	TestEqual(TEXT("Far control yaw turns at speed 8"), Settings->YawTurnSpeedFar, 8.f);
	TestEqual(TEXT("Far control yaw leads by half the orbit rate"), Settings->YawLeadFractionFar, 0.5f);
	TestEqual(TEXT("The yaw speed-up limit is off"), Settings->YawMaxAcceleration, 0.f);
	TestEqual(TEXT("The movement basis yaw cap is off"), Settings->YawMaxDegreesPerSecond, 0.f);
	TestEqual(TEXT("The camera reaches full turn speed 10% of the screen past the dead zone"), Settings->YawDeadZoneSoftWidth, 0.1f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnFacingYawTest, "BossFight.MovementAndCamera.LockOnFacingYaw",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnFacingYawTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnPointTestData;
	constexpr float MinDistance = 100.f;
	constexpr float YawTolerance = 0.1f;

	USkeletalMesh* DragonMesh = LoadObject<USkeletalMesh>(nullptr, DragonMeshPath);
	if (!TestNotNull(TEXT("SK_Dragon loads"), DragonMesh))
	{
		return false;
	}
	FBFTestWorld World;
	ABFTestLockOnTarget* Target = ABFTestLockOnTarget::SpawnTestTarget(World.Get(), DragonMesh, FTransform(FRotator(0.f, 37.f, 0.f), FVector(1000.f, 500.f, 30.f)), { HeadBone });
	if (!TestNotNull(TEXT("The test target spawns"), Target))
	{
		return false;
	}

	const FVector Player(0.f, 0.f, 90.f);
	const FVector Head = BFLockOnTargeting::GetPointLocation(*Target, HeadBone);
	const float ActorYaw = (Target->GetActorLocation() - Player).Rotation().Yaw;
	const TOptional<float> PointYaw = BFLockOnTargeting::GetFacingYaw(Player, Head, MinDistance);
	if (!TestTrue(TEXT("The Head point gives a facing yaw"), PointYaw.IsSet()))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("point_yaw=%.3f actor_yaw=%.3f diff=%.3f"), PointYaw.GetValue(), ActorYaw, FMath::FindDeltaAngleDegrees(ActorYaw, PointYaw.GetValue())));
	TestTrue(TEXT("The point yaw matches the yaw to the Head position"), FMath::Abs(FMath::FindDeltaAngleDegrees((Head - Player).Rotation().Yaw, PointYaw.GetValue())) <= YawTolerance);
	TestTrue(TEXT("The point yaw differs from the actor location yaw"), FMath::Abs(FMath::FindDeltaAngleDegrees(ActorYaw, PointYaw.GetValue())) > 1.f);

	const FVector Inside = Player + FVector(99.f, 0.f, 500.f);
	const FVector Outside = Player + FVector(0.f, 101.f, 500.f);
	TestFalse(TEXT("A point 99 cm away horizontally has no facing, however high"), BFLockOnTargeting::GetFacingYaw(Player, Inside, MinDistance).IsSet());
	TestFalse(TEXT("A point straight above has no facing"), BFLockOnTargeting::GetFacingYaw(Player, Player + FVector(0.f, 0.f, 300.f), MinDistance).IsSet());
	const TOptional<float> OutsideYaw = BFLockOnTargeting::GetFacingYaw(Player, Outside, MinDistance);
	TestTrue(TEXT("A point 101 cm away horizontally has a facing"), OutsideYaw.IsSet() && FMath::Abs(OutsideYaw.GetValue() - 90.f) <= YawTolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFLockOnPointLocationTest, "BossFight.MovementAndCamera.LockOnPointLocation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFLockOnPointLocationTest::RunTest(const FString& Parameters)
{
	using namespace BFLockOnPointTestData;

	USkeletalMesh* DragonMesh = LoadObject<USkeletalMesh>(nullptr, DragonMeshPath);
	if (!TestNotNull(TEXT("SK_Dragon loads"), DragonMesh))
	{
		return false;
	}

	FBFTestWorld World;
	const FTransform SpawnTransform(FRotator(0.f, 37.f, 0.f), FVector(1000.f, 500.f, 30.f));
	ABFTestLockOnTarget* Target = ABFTestLockOnTarget::SpawnTestTarget(World.Get(), DragonMesh, SpawnTransform, { HeadBone, NAME_None, MissingBone });
	if (!TestNotNull(TEXT("The test target spawns"), Target))
	{
		return false;
	}

	const USkeletalMeshComponent* Mesh = Target->GetMesh();
	const int32 HeadIndex = DragonMesh->GetRefSkeleton().FindBoneIndex(HeadBone);
	if (!TestTrue(TEXT("SK_Dragon has the Head bone"), HeadIndex != INDEX_NONE))
	{
		return false;
	}
	const FVector ExpectedHead = (FAnimationRuntime::GetComponentSpaceTransformRefPose(DragonMesh->GetRefSkeleton(), HeadIndex) * Mesh->GetComponentTransform()).GetLocation();
	const FVector ActorLocation = Target->GetActorLocation();

	const FVector Head = BFLockOnTargeting::GetPointLocation(*Target, HeadBone);
	AddInfo(FString::Printf(TEXT("head=%s expected=%s actor=%s error=%.4f"), *Head.ToCompactString(), *ExpectedHead.ToCompactString(), *ActorLocation.ToCompactString(), FVector::Dist(Head, ExpectedHead)));
	TestTrue(TEXT("The Head point is the Head bone origin"), FVector::Dist(Head, ExpectedHead) <= BoneTolerance);
	TestTrue(TEXT("The Head point is not the actor location"), FVector::Dist(Head, ActorLocation) > 100.f);
	TestFalse(TEXT("Head is not a missing bone"), BFLockOnTargeting::IsMissingBone(*Target, HeadBone));

	const FVector Empty = BFLockOnTargeting::GetPointLocation(*Target, NAME_None);
	TestTrue(TEXT("An empty bone name is the actor location"), FVector::Dist(Empty, ActorLocation) <= BoneTolerance);
	TestFalse(TEXT("An empty bone name is not a missing bone"), BFLockOnTargeting::IsMissingBone(*Target, NAME_None));

	const FVector Missing = BFLockOnTargeting::GetPointLocation(*Target, MissingBone);
	TestTrue(TEXT("A missing bone is the actor location"), FVector::Dist(Missing, ActorLocation) <= BoneTolerance);
	TestTrue(TEXT("A missing bone is reported missing"), BFLockOnTargeting::IsMissingBone(*Target, MissingBone));

	AddExpectedMessagePlain(TEXT("BFLockOn point bone missing"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	TSet<TPair<FObjectKey, FName>> Warned;
	for (int32 Tick = 0; Tick < 3; ++Tick)
	{
		const FVector Resolved = BFLockOnTargeting::ResolvePointLocation(*Target, MissingBone, Warned);
		TestTrue(TEXT("Resolving a missing bone gives the actor location"), FVector::Dist(Resolved, ActorLocation) <= BoneTolerance);
		BFLockOnTargeting::ResolvePointLocation(*Target, HeadBone, Warned);
		BFLockOnTargeting::ResolvePointLocation(*Target, NAME_None, Warned);
	}
	TestEqual(TEXT("Only the missing bone is remembered as warned"), Warned.Num(), 1);
	return true;
}

#endif
