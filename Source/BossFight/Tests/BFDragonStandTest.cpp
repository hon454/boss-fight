#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimMontage.h"
#include "Boss/BFBossAnimInstance.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/SkeletalMeshComponent.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonStandTest, "BossFight.Dragon.Stand.StartsOverAfterAnAttack",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonStandTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_TailSwipeDouble.DA_Dragon_Attack_TailSwipeDouble");
	constexpr float TickSeconds = 1.f / 60.f;

	using FPose = TArray<FVector>;

	FPose ReadPose(const USkeletalMeshComponent& Mesh)
	{
		FPose Pose;
		for (const FTransform& Bone : Mesh.GetComponentSpaceTransforms())
		{
			Pose.Add(Bone.GetLocation());
		}
		return Pose;
	}

	double DistanceToNearest(const FPose& Pose, TConstArrayView<FPose> Others)
	{
		double Nearest = TNumericLimits<double>::Max();
		for (const FPose& Other : Others)
		{
			double Farthest = 0.0;
			for (int32 Bone = 0; Bone < Pose.Num(); ++Bone)
			{
				Farthest = FMath::Max(Farthest, FVector::Dist(Pose[Bone], Other[Bone]));
			}
			Nearest = FMath::Min(Nearest, Farthest);
		}
		return Nearest;
	}
}

// The attack clips end on the first pose of the standing clip. If the clip goes on from where the attack covered it, the whole body slides to
// another pose within the blend: the head by 4 m and the tail by 16 m (Q-137).
bool FBFDragonStandTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonStandTestData;

	constexpr int32 FramesBeforeAttack = 210;
	constexpr double SamePose = 1.0;
	constexpr double OtherPose = 100.0;

	FBFTestWorld World;
	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestNotNull(TEXT("The dragon loads"), DragonClass) || !TestNotNull(TEXT("The attack loads"), Attack))
	{
		return false;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.CustomPreSpawnInitialization = [](AActor* Actor) { CastChecked<ABFBossCharacter>(Actor)->bStartAIOnBeginPlay = false; };
	ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
	ABFTrainingDummy* Player = World.Spawn<ABFTrainingDummy>();
	UBFBossAnimInstance* Anim = Dragon ? Cast<UBFBossAnimInstance>(Dragon->GetMesh()->GetAnimInstance()) : nullptr;
	if (!TestNotNull(TEXT("The dragon has its anim instance"), Anim) || !TestNotNull(TEXT("The player spawns"), Player) || !TestTrue(TEXT("The dragon stands on a floor"), World.StandOnFloor(*Dragon)))
	{
		return false;
	}
	Player->SetActorEnableCollision(false);
	Anim->SetLookAtEnabled(false);
	const auto Tick = [&World]()
	{
		++GFrameCounter;
		World.Get()->Tick(LEVELTICK_All, TickSeconds);
	};

	// By the end of the attack the standing clip has played for the length of the blend.
	const int32 FirstFrames = FMath::CeilToInt32(Attack->Montage->BlendOut.GetBlendTime() / TickSeconds) + 15;
	TArray<FPose> First;
	for (int32 Frame = 0; Frame < FramesBeforeAttack; ++Frame)
	{
		Tick();
		if (Frame < FirstFrames)
		{
			First.Add(ReadPose(*Dragon->GetMesh()));
		}
	}
	const double Before = DistanceToNearest(ReadPose(*Dragon->GetMesh()), First);
	TestTrue(FString::Printf(TEXT("The standing clip is far from its start when the attack starts (%.1f cm)"), Before), Before > OtherPose);

	if (!TestTrue(TEXT("The attack starts"), Dragon->GetCombat()->StartAttack(Player, Attack)))
	{
		return false;
	}
	const int32 MaxFrames = FMath::CeilToInt32(2.f * Attack->Montage->GetPlayLength() / (Attack->PlayRate * TickSeconds));
	for (int32 Frame = 0; Frame < MaxFrames && Dragon->GetCombat()->IsAttacking(); ++Frame)
	{
		Tick();
	}
	TestFalse(TEXT("The attack ends"), Dragon->GetCombat()->IsAttacking());
	const double After = DistanceToNearest(ReadPose(*Dragon->GetMesh()), First);
	AddInfo(FString::Printf(TEXT("TABLE stand|before_cm=%.2f|after_cm=%.2f"), Before, After));
	TestTrue(FString::Printf(TEXT("After the attack the standing clip has started over (%.1f cm)"), After), After <= SamePose);
	return true;
}

#endif
