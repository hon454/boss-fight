#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFBossAttackAbility.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossProjectileDefinition.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/BFTestDummies.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBackJumpBreathReachTest, "BossFight.Dragon.BackJumpBreath.HitsOnceWherePlayerStands",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonBackJumpBreathTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_BackJumpBreath.DA_Dragon_Attack_BackJumpBreath");
	const TCHAR* const ProjectilePath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Projectile_BackJumpBreath.DA_Dragon_Projectile_BackJumpBreath");
	constexpr float TickSeconds = 1.f / 60.f;

	struct FSpot
	{
		float Distance = 0.f;
		// Degrees from the dragon's facing; positive is its right.
		float Angle = 0.f;
		TArray<float> HitTimes;
	};

	struct FJumpRun
	{
		// The largest rise of the fan's middle line above level while it burns, degrees.
		double HighestFlame = -90.0;
		float LargestTurn = 0.f;
		int32 FlameFrames = 0;
	};

	FFloatInterval FindFlame(const UAnimMontage& Montage)
	{
		TArray<FFloatInterval> Intervals;
		UBFBossAttackAbility::FindAttackIntervals(Montage, Intervals);
		return Intervals.Num() == 1 ? Intervals[0] : FFloatInterval(-1.f, -1.f);
	}

	// The target stands beside the dragon, so a dragon that followed it would turn.
	bool PlayJump(FAutomationTestBase& Test, const UBFBossAttackDefinition& Attack, const UBFBossProjectileDefinition& Projectile, const FFloatInterval& Flame, TArray<FSpot>& Spots, FJumpRun& OutRun)
	{
		FBFTestWorld World;
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		ABFTrainingDummy* Target = World.Spawn<ABFTrainingDummy>();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.CustomPreSpawnInitialization = [](AActor* Actor)
		{
			ABFBossCharacter* Boss = CastChecked<ABFBossCharacter>(Actor);
			Boss->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
			Boss->bStartAIOnBeginPlay = false;
		};
		ABFBossCharacter* Dragon = DragonClass ? World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params) : nullptr;
		UAnimInstance* AnimInstance = Dragon ? Dragon->GetMesh()->GetAnimInstance() : nullptr;
		if (!Test.TestNotNull(TEXT("The target spawns"), Target) || !Test.TestNotNull(TEXT("Dragon spawns with its anim instance"), AnimInstance))
		{
			return false;
		}
		Target->GetCharacterMovement()->GravityScale = 0.f;
		Target->SetActorLocation(FVector(0.f, 5000.f, 0.f));
		Dragon->GetCharacterMovement()->GravityScale = 0.f;
		TBFTestDummies<> Players;
		for (const FSpot& Spot : Spots)
		{
			// On the dragon's ground.
			const float Height = Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			Players.Add(World, FRotator(0.f, Spot.Angle, 0.f).Vector() * Spot.Distance + FVector(0.f, 0.f, Height));
		}
		if (!Test.TestTrue(TEXT("The attack starts"), Dragon->GetCombat()->StartAttack(Target, &Attack)))
		{
			return false;
		}

		for (int32 Frame = 0; Frame < 600; ++Frame)
		{
			Players.HoldPlaces();
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
			if (!AnimInstance->Montage_IsPlaying(Attack.Montage))
			{
				return true;
			}
			const float Position = AnimInstance->Montage_GetPosition(Attack.Montage);
			OutRun.LargestTurn = FMath::Max(OutRun.LargestTurn, FMath::Abs(FRotator::NormalizeAxis(Dragon->GetActorRotation().Yaw)));
			if (Flame.Contains(Position))
			{
				const FVector Middle = Dragon->GetMesh()->GetSocketTransform(Projectile.SpawnBone).TransformVectorNoScale(Projectile.SpawnDirection.GetSafeNormal());
				OutRun.HighestFlame = FMath::Max(OutRun.HighestFlame, FMath::RadiansToDegrees(FMath::Asin(Middle.Z)));
				++OutRun.FlameFrames;
			}
			Players.ReadHits([&Spots, Position](int32 Index) { Spots[Index].HitTimes.Add(Position); });
		}
		Test.AddError(TEXT("The jump did not end"));
		return false;
	}
}

bool FBFDragonBackJumpBreathReachTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonBackJumpBreathTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	const UBFBossProjectileDefinition* Projectile = LoadObject<UBFBossProjectileDefinition>(nullptr, ProjectilePath);
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestNotNull(TEXT("The projectile loads"), Projectile))
	{
		return false;
	}
	const FFloatInterval Flame = FindFlame(*Attack->Montage);
	if (!TestTrue(TEXT("The attack has one flame"), Flame.Min >= 0.f))
	{
		return false;
	}
	const float SecondsInAir = Flame.Size() + Projectile->Range / Projectile->Speed;
	TestTrue(FString::Printf(TEXT("Two hits are further apart (%.2f s) than the first launch and the last sphere's end (%.2f s)"), Projectile->MinHitInterval, SecondsInAir),
		Projectile->MinHitInterval > SecondsInAir);

	TArray<FSpot> Spots = { { 0.f, 0.f }, { 200.f, 0.f }, { 400.f, 0.f }, { 600.f, 0.f }, { 800.f, 0.f }, { 950.f, 0.f }, { 600.f, 30.f }, { 600.f, -30.f }, { 950.f, 30.f }, { 950.f, -30.f },
		{ 400.f, 90.f }, { 400.f, -90.f }, { 400.f, 180.f } };
	FJumpRun Run;
	if (!PlayJump(*this, *Attack, *Projectile, Flame, Spots, Run))
	{
		return false;
	}
	for (const FSpot& Spot : Spots)
	{
		AddInfo(FString::Printf(TEXT("%.0f cm, %.0f degrees: %d hits, the first at %.2f s"), Spot.Distance, Spot.Angle, Spot.HitTimes.Num(), Spot.HitTimes.IsEmpty() ? -1.f : Spot.HitTimes[0]));
		TestEqual(FString::Printf(TEXT("Hits on a player %.0f cm away at %.0f degrees"), Spot.Distance, Spot.Angle), Spot.HitTimes.Num(), 1);
	}
	TestTrue(TEXT("The flame was seen"), Run.FlameFrames > 60);
	TestTrue(FString::Printf(TEXT("The flame never rises above level (%.1f degrees)"), Run.HighestFlame), Run.HighestFlame < 0.0);
	TestTrue(FString::Printf(TEXT("The dragon does not turn to its target (%.2f degrees)"), Run.LargestTurn), Run.LargestTurn < 0.1f);
	return true;
}

#endif
