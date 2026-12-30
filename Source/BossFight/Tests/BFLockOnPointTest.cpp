#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AnimationRuntime.h"
#include "Combat/BFLockOnTargeting.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Tests/BFTestLockOnTarget.h"
#include "Tests/BFTestWorld.h"

namespace BFLockOnPointTestData
{
	const TCHAR* DragonMeshPath = TEXT("/Game/_ThirdParty/UltimateDragonBoss/Meshes/SK_Dragon.SK_Dragon");
	const FName HeadBone(TEXT("Head"));
	const FName MissingBone(TEXT("BF_NoSuchBone"));
	constexpr float BoneTolerance = 0.1f;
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
