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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFlameSweepReachTest, "BossFight.Dragon.FlameSweep.HitsRightSideOnce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonFlameSweepTestData
{
	const TCHAR* const ProjectilePath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Projectile_FlameSweep.DA_Dragon_Projectile_FlameSweep");
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_FlameSweep.DA_Dragon_Attack_FlameSweep");
	constexpr float TickSeconds = 1.f / 60.f;
	// The last flame leaves at 5.66 s and flies for 0.63 s.
	constexpr float StopAt = 6.4f;

	struct FPlace
	{
		float Distance = 0.f;
		// Degrees from the dragon's facing; positive is its right.
		float Angle = 0.f;
		int32 ExpectedHits = 0;
		int32 Hits = 0;
		float HitAt = -1.f;
	};

	// The target stands on the dragon's left, so a dragon that followed it would turn.
	bool PlaySweep(FAutomationTestBase& Test, const UBFBossAttackDefinition& Attack, TArray<FPlace>& Places, float& OutLargestTurn)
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
		Target->SetActorLocation(FVector(0.f, -5000.f, 0.f));
		Dragon->GetCharacterMovement()->GravityScale = 0.f;
		TBFTestDummies<> Players;
		for (const FPlace& Place : Places)
		{
			// On the dragon's ground.
			const float Height = Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
			Players.Add(World, FRotator(0.f, Place.Angle, 0.f).Vector() * Place.Distance + FVector(0.f, 0.f, Height));
		}
		if (!Test.TestTrue(TEXT("The attack starts"), Dragon->GetCombat()->StartAttack(Target, &Attack)))
		{
			return false;
		}

		OutLargestTurn = 0.f;
		for (int32 Frame = 0; Frame < 600; ++Frame)
		{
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
	TArray<FPlace> Places;
	for (const float Distance : { 1600.f, 1700.f, 2200.f })
	{
		for (const float Angle : { 30.f, 45.f, 60.f, 75.f })
		{
			Places.Add({ Distance, Angle, 1 });
		}
	}
	for (const float Angle : { -60.f, -30.f, 0.f, 30.f, 60.f })
	{
		constexpr float InsideDistance = 900.f;
		Places.Add({ InsideDistance, Angle, 0 });
	}
	float LargestTurn = 0.f;
	if (!PlaySweep(*this, *Attack, Places, LargestTurn))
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

#endif
