#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFBossAttackAbility.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossAttackPhaseRules.h"
#include "Character/BFBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Tests/BFTestBossAttacks.h"

namespace BFBossAttackPhaseTestData
{
	// docs/game-rules.md "선딜레이 규칙": the tell and the attack together take at least 340 ms; the follow-through pose at least 170 ms.
	constexpr float MinWindup = 0.34f;
	constexpr float MinFollowThrough = 0.17f;
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossAttackWindupRuleTest, "BossFight.Dragon.Attack.WindupRule",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossAttackWindupRuleTest::RunTest(const FString& Parameters)
{
	using namespace BFBossAttackPhaseTestData;

	const UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	const USkeletalMesh* DragonMesh = DragonClass ? GetDefault<ABFBossCharacter>(DragonClass)->GetMesh()->GetSkeletalMeshAsset() : nullptr;
	if (!TestNotNull(TEXT("The dragon has a mesh"), DragonMesh))
	{
		return false;
	}
	for (const UBFBossAttackDefinition* Attack : BFTestBossAttacks::LoadDragonAttacks(*this))
	{
		const FString Name = Attack->GetName();
		// A list shorter than the windows falls back to the shared value without a word (BFBoneSweepRules::SelectWindowShapes, GetHitAttackForWindow).
		const int32 HitWindows = BFTestBossAttacks::CountHitWindows(*Attack->Montage);
		TestTrue(FString::Printf(TEXT("%s has shapes for each of its %d hit windows or for none (%d)"), *Name, HitWindows, Attack->WindowShapes.Num()),
			Attack->WindowShapes.IsEmpty() || Attack->WindowShapes.Num() == HitWindows);
		TestTrue(FString::Printf(TEXT("%s has a hit attack for each of its %d hit windows or for none (%d)"), *Name, HitWindows, Attack->WindowHitAttacks.Num()),
			Attack->WindowHitAttacks.IsEmpty() || Attack->WindowHitAttacks.Num() == HitWindows);
		const auto CheckBones = [this, &Name, DragonMesh](TConstArrayView<FBFBoneSweepShape> Shapes)
		{
			for (const FBFBoneSweepShape& Shape : Shapes)
			{
				TestTrue(FString::Printf(TEXT("%s sweeps the bone %s, which the dragon has"), *Name, *Shape.Bone.ToString()), DragonMesh->GetRefSkeleton().FindBoneIndex(Shape.Bone) != INDEX_NONE);
				TestTrue(FString::Printf(TEXT("%s sweeps to the bone %s, which the dragon has"), *Name, *Shape.EndBone.ToString()),
					!Shape.IsCapsule() || DragonMesh->GetRefSkeleton().FindBoneIndex(Shape.EndBone) != INDEX_NONE);
			}
		};
		CheckBones(Attack->Shapes);
		for (const FBFBoneSweepShapeList& List : Attack->WindowShapes)
		{
			CheckBones(List.Shapes);
		}
		for (const FName Section : { Attack->OptionalLinkFrom, Attack->OptionalLinkTo })
		{
			TestTrue(FString::Printf(TEXT("%s links the section %s, which its montage has"), *Name, *Section.ToString()), Section.IsNone() || Attack->Montage->IsValidSectionName(Section));
		}

		TArray<FFloatInterval> Intervals;
		UBFBossAttackAbility::FindAttackIntervals(*Attack->Montage, Intervals);
		const float Rate = Attack->Montage->RateScale * Attack->PlayRate;
		const FBFBossAttackPhases Phases = BFBossAttackPhaseRules::Measure(Intervals, Attack->FollowThroughEnd, Rate);
		AddInfo(FString::Printf(TEXT("%s windup=%.3fs follow_through=%.3fs windows=%d"), *Name, Phases.Windup, Phases.FollowThrough, Intervals.Num()));
		TestTrue(FString::Printf(TEXT("%s has a hit window or a projectile window"), *Name), Phases.bHasAttack);
		// Facing locks ahead of the first interval of either kind, so a breath that hits only through projectiles locks too.
		TestTrue(FString::Printf(TEXT("%s locks facing at its first attack interval"), *Name),
			Intervals.Num() > 0 && FMath::IsNearlyEqual(UBFBossAttackAbility::FindFirstAttackStart(*Attack->Montage), Intervals[0].Min));
		TestTrue(FString::Printf(TEXT("%s windup %.3fs is at least %.2fs"), *Name, Phases.Windup, MinWindup), Phases.Windup >= MinWindup);
		TestTrue(FString::Printf(TEXT("%s follow-through %.3fs is at least %.2fs"), *Name, Phases.FollowThrough, MinFollowThrough), Phases.FollowThrough >= MinFollowThrough);
		TestTrue(FString::Printf(TEXT("%s follow-through ends inside the montage"), *Name), Attack->FollowThroughEnd <= Attack->Montage->GetPlayLength() + KINDA_SMALL_NUMBER);
	}
	return true;
}

#endif
