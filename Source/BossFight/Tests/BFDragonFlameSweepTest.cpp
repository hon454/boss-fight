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
#include "StateTree.h"
#include "Tests/BFTestDummies.h"
#include "Tests/BFTestPlayerMovement.h"
#include "Tests/BFTestStateTree.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFlameSweepReachTest, "BossFight.Dragon.FlameSweep.HitsRightSideOnce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFlameSweepRunInTest, "BossFight.Dragon.FlameSweep.RunningInAtOnceIsSafe",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFlameSweepBackAwayTest, "BossFight.Dragon.FlameSweep.BackingAwayIsHit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonFlameSweepTestData
{
	const TCHAR* const ProjectilePath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Projectile_FlameSweep.DA_Dragon_Projectile_FlameSweep");
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_FlameSweep.DA_Dragon_Attack_FlameSweep");
	const TCHAR* const TreePath = TEXT("/Game/_BossFight/Dragon/AI/ST_Dragon.ST_Dragon");
	constexpr float TickSeconds = 1.f / 60.f;

	struct FPlace
	{
		float Distance = 0.f;
		// Degrees from the dragon's facing; positive is its right.
		float Angle = 0.f;
		int32 ExpectedHits = 0;
		// Seconds into the attack at which the player starts to run. Negative for one who stands.
		float RunsFrom = -1.f;
		// Backs away from the dragon, locked on, instead of running to it.
		bool bBacksAway = false;
		int32 Hits = 0;
		float HitAt = -1.f;
	};

	// Where the target stands when the dragon picks the sweep, from the tree.
	TOptional<BFTestStateTree::FBFTestPickRange> ReadPick(FAutomationTestBase& Test)
	{
		const UStateTree* Tree = LoadObject<UStateTree>(nullptr, TreePath);
		const FCompactStateTreeState* State = Tree ? BFTestStateTree::FindState(*Tree, TEXT("FlameSweep")) : nullptr;
		const TOptional<BFTestStateTree::FBFTestPickRange> Pick = State ? BFTestStateTree::ReadPickRange(*Tree, *State) : TOptional<BFTestStateTree::FBFTestPickRange>();
		if (!Test.TestTrue(TEXT("The tree says where the target of the sweep stands"), Pick.IsSet() && Pick->NarrowestAngle.IsSet()))
		{
			return {};
		}
		return Pick;
	}

	// The target stands on the dragon's left, so a dragon that followed it would turn.
	bool PlaySweep(FAutomationTestBase& Test, const UBFBossAttackDefinition& Attack, const UBFBossProjectileDefinition& Projectile, TArray<FPlace>& Places, float& OutLargestTurn)
	{
		TArray<FFloatInterval> Flames;
		UBFBossAttackAbility::FindAttackIntervals(*Attack.Montage, Flames);
		if (!Test.TestEqual(TEXT("The attack has one flame"), Flames.Num(), 1))
		{
			return false;
		}
		const UBFPlayerMovementSettings* Movement = BFLoadPlayerMovement(Test);
		if (!Movement)
		{
			return false;
		}
		const float StopAt = Flames[0].Max + Projectile.Range / Projectile.Speed + 0.1f;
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
		Target->SetActorLocation(FVector(0.f, -5000.f, 0.f));
		Dragon->GetCharacterMovement()->GravityScale = 0.f;
		TBFTestDummies<> Players;
		// On the dragon's ground.
		const float Height = Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const auto Locate = [Height, Movement](const FPlace& Place, float Seconds)
		{
			const float Speed = Place.bBacksAway ? -Movement->LockOnRunSpeed : Movement->RunSpeed;
			const float Run = Place.RunsFrom < 0.f ? 0.f : FMath::Max(0.f, Seconds - Place.RunsFrom) * Speed;
			return FRotator(0.f, Place.Angle, 0.f).Vector() * FMath::Max(0.f, Place.Distance - Run) + FVector(0.f, 0.f, Height);
		};
		for (const FPlace& Place : Places)
		{
			Players.Add(World, Locate(Place, 0.f));
		}
		if (!Test.TestTrue(TEXT("The attack starts"), Dragon->GetCombat()->StartAttack(Target, &Attack)))
		{
			return false;
		}

		OutLargestTurn = 0.f;
		for (int32 Frame = 0; Frame < 600; ++Frame)
		{
			for (int32 Index = 0; Index < Places.Num(); ++Index)
			{
				Players.Move(Index, Locate(Places[Index], Frame * TickSeconds));
			}
			Players.HoldPlaces();
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
			const float Position = AnimInstance->Montage_GetPosition(Attack.Montage);
			Players.ReadHits([&Places, Position](int32 Index)
			{
				++Places[Index].Hits;
				Places[Index].HitAt = Position;
			});
			OutLargestTurn = FMath::Max(OutLargestTurn, FMath::Abs(FRotator::NormalizeAxis(Dragon->GetActorRotation().Yaw)));
			if (Position >= StopAt)
			{
				return true;
			}
		}
		Test.AddError(TEXT("The sweep did not play past its last flame"));
		return false;
	}
}

bool FBFDragonFlameSweepReachTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonFlameSweepTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	const UBFBossProjectileDefinition* Projectile = LoadObject<UBFBossProjectileDefinition>(nullptr, ProjectilePath);
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestNotNull(TEXT("The projectile loads"), Projectile))
	{
		return false;
	}
	TArray<FFloatInterval> Flames;
	UBFBossAttackAbility::FindAttackIntervals(*Attack->Montage, Flames);
	if (!TestEqual(TEXT("The attack has one flame"), Flames.Num(), 1))
	{
		return false;
	}
	const float SecondsInAir = Flames[0].Size() + Projectile->Range / Projectile->Speed;
	TestTrue(FString::Printf(TEXT("Two hits are further apart (%.2f s) than the first launch and the last sphere's end (%.2f s)"), Projectile->MinHitInterval, SecondsInAir),
		Projectile->MinHitInterval > SecondsInAir);
	const TOptional<BFTestStateTree::FBFTestPickRange> Pick = ReadPick(*this);
	if (!Pick)
	{
		return false;
	}
	TestEqual(TEXT("The dragon picks the sweep for a target on its right"), Pick->Side, 1.f);
	TArray<FPlace> Places;
	// Everywhere the dragon picks it.
	for (const float Distance : { Pick->Nearest, 0.5f * (Pick->Nearest + Pick->Farthest), Pick->Farthest })
	{
		for (const float Angle : { *Pick->NarrowestAngle, 0.5f * (*Pick->NarrowestAngle + Pick->WidestAngle), Pick->WidestAngle })
		{
			Places.Add({ Distance, Angle, 1 });
		}
	}
	// Nearer the flame is narrow and passes only the front. A player can come there in the middle of the attack.
	const TPair<float, float> Reaches[] = { { 1100.f, 50.f }, { 1200.f, 60.f }, { 1400.f, 80.f }, { 1600.f, 90.f }, { 2500.f, 90.f } };
	for (const TPair<float, float>& Reach : Reaches)
	{
		for (const float Angle : { 0.f, 0.5f * Reach.Value, Reach.Value })
		{
			Places.Add({ Reach.Key, Angle, 1 });
		}
	}
	// The fire starts at the mouth, 10 m from the root, so nobody next to the body is hit: that is the place to strike back from.
	for (const float Angle : { -60.f, -30.f, 0.f, 30.f, 60.f, 90.f })
	{
		Places.Add({ 800.f, Angle, 0 });
	}
	// Under the head the fire passes overhead. These players keep their places. In the game the head pushes a player who stands 10 m away outward:
	// at these angles he stays under it, and in front of it he comes to the fire and is hit. So the front at 10 m is not checked here.
	for (const float Angle : { 50.f, 60.f })
	{
		Places.Add({ 1000.f, Angle, 0 });
	}
	// The hits end 35 to 39 m from the root. Beyond them nobody is hit.
	for (const float Angle : { 0.f, *Pick->NarrowestAngle, 0.5f * (*Pick->NarrowestAngle + Pick->WidestAngle), Pick->WidestAngle })
	{
		Places.Add({ 4000.f, Angle, 0 });
	}
	float LargestTurn = 0.f;
	if (!PlaySweep(*this, *Attack, *Projectile, Places, LargestTurn))
	{
		return false;
	}
	for (const FPlace& Place : Places)
	{
		AddInfo(FString::Printf(TEXT("%.0f cm, %.0f degrees: %d hits, the last at %.2f s"), Place.Distance, Place.Angle, Place.Hits, Place.HitAt));
		TestEqual(FString::Printf(TEXT("Hits on a player %.0f cm away at %.0f degrees"), Place.Distance, Place.Angle), Place.Hits, Place.ExpectedHits);
	}
	TestTrue(FString::Printf(TEXT("The dragon does not turn to its target (%.2f degrees)"), LargestTurn), LargestTurn < 0.1f);
	return true;
}

// The chance to strike back: the fire comes later than a run from the middle of the sweep's range to the free place next to the body takes. A
// player who starts to run only when the fire is on the way is caught by it.
bool FBFDragonFlameSweepRunInTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonFlameSweepTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	const UBFBossProjectileDefinition* Projectile = LoadObject<UBFBossProjectileDefinition>(nullptr, ProjectilePath);
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestNotNull(TEXT("The projectile loads"), Projectile))
	{
		return false;
	}
	TArray<FPlace> Places;
	for (const float Angle : { 30.f, 50.f, 70.f })
	{
		Places.Add({ 1900.f, Angle, 0, 0.f });
		Places.Add({ 1900.f, Angle, 1, 3.5f });
	}
	float LargestTurn = 0.f;
	if (!PlaySweep(*this, *Attack, *Projectile, Places, LargestTurn))
	{
		return false;
	}
	for (const FPlace& Place : Places)
	{
		TestEqual(FString::Printf(TEXT("Hits on a player at %.0f degrees who runs in from %.0f cm after %.1f s (the last at %.2f s)"), Place.Angle, Place.Distance, Place.RunsFrom, Place.HitAt), Place.Hits, Place.ExpectedHits);
	}
	return true;
}

// Backing away is no way out: from the near end of the sweep's range not even at once, from the far end not once the fire has come.
bool FBFDragonFlameSweepBackAwayTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonFlameSweepTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	const UBFBossProjectileDefinition* Projectile = LoadObject<UBFBossProjectileDefinition>(nullptr, ProjectilePath);
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestNotNull(TEXT("The projectile loads"), Projectile))
	{
		return false;
	}
	TArray<FFloatInterval> Flames;
	UBFBossAttackAbility::FindAttackIntervals(*Attack->Montage, Flames);
	if (!TestEqual(TEXT("The attack has one flame"), Flames.Num(), 1))
	{
		return false;
	}
	const TOptional<BFTestStateTree::FBFTestPickRange> Pick = ReadPick(*this);
	const UBFPlayerMovementSettings* Movement = BFLoadPlayerMovement(*this);
	// At no speed the players would stand, and be hit for that.
	if (!Pick || !Movement || !TestTrue(TEXT("A locked-on player runs"), Movement->LockOnRunSpeed > 0.f))
	{
		return false;
	}
	TArray<FPlace> Places;
	for (const float Angle : { *Pick->NarrowestAngle, 0.5f * (*Pick->NarrowestAngle + Pick->WidestAngle), Pick->WidestAngle })
	{
		Places.Add({ Pick->Nearest, Angle, 1, 0.f, true });
		Places.Add({ Pick->Farthest, Angle, 1, Flames[0].Min, true });
	}
	float LargestTurn = 0.f;
	if (!PlaySweep(*this, *Attack, *Projectile, Places, LargestTurn))
	{
		return false;
	}
	for (const FPlace& Place : Places)
	{
		TestEqual(FString::Printf(TEXT("Hits on a player at %.0f degrees who backs away from %.0f cm after %.1f s (the last at %.2f s)"), Place.Angle, Place.Distance, Place.RunsFrom, Place.HitAt), Place.Hits, Place.ExpectedHits);
	}
	return true;
}

#endif
