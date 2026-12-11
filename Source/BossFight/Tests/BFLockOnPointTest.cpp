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
