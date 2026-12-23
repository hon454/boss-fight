#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossProjectileDefinition.h"
#include "Boss/BFBossProjectileRules.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/BFDragonFlameTest.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBackJumpBreathSourceTest, "BossFight.Dragon.BackJumpBreath.FlameAndHitsShareOrigin",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBackJumpBreathReachTest, "BossFight.Dragon.BackJumpBreath.HitsOnceWherePlayerStands",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBackJumpBreathRecoveryTest, "BossFight.Dragon.BackJumpBreath.RestsAfterLanding",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonBackJumpBreathTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_BackJumpBreath.DA_Dragon_Attack_BackJumpBreath");
	const TCHAR* const ProjectilePath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Projectile_BackJumpBreath.DA_Dragon_Projectile_BackJumpBreath");
	const TCHAR* const CuePath = TEXT("/Game/_BossFight/Dragon/Cues/GC_Dragon_BackJumpBreath.GC_Dragon_BackJumpBreath_C");
	const FName MuzzleSocket = TEXT("BreathMuzzle");
	// The flame the user confirmed with the clip, in the space of the muzzle socket.
	const FVector ConfirmedFlame(0.971, 0.023, -0.237);
	constexpr float ConfirmedWidth = 40.f;
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float PlayerHP = 100000.f;

	struct FJumpRun
	{
		TArray<float> HitTimes;
		// The largest rise of the fan's middle line above level while it burns, degrees.
		double HighestFlame = -90.0;
		// The largest angle between the hits' middle line and the confirmed flame, degrees.
		double FlameError = 0.0;
		FVector Travel = FVector::ZeroVector;
		float LargestTurn = 0.f;
		int32 FlameFrames = 0;
	};

	double DegreesBetween(const FVector& A, const FVector& B)
	{
		return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(A.GetSafeNormal().Dot(B.GetSafeNormal()), -1.0, 1.0)));
	}

	FFloatInterval FindFlame(const UAnimMontage& Montage)
	{
		TArray<FFloatInterval> Intervals;
		UBFBossAttackAbility::FindAttackIntervals(Montage, Intervals);
		return Intervals.Num() == 1 ? Intervals[0] : FFloatInterval(-1.f, -1.f);
	}

	bool PlayJump(FAutomationTestBase& Test, const UBFBossAttackDefinition& Attack, const UBFBossProjectileDefinition& Projectile, const FFloatInterval& Flame, float Distance,
		float Angle, FJumpRun& OutRun)
	{
		FBFTestWorld World;
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		ABFTrainingDummy* Player = World.Spawn<ABFTrainingDummy>();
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
		if (!Test.TestNotNull(TEXT("Player spawns"), Player) || !Test.TestNotNull(TEXT("Dragon spawns with its anim instance"), AnimInstance))
		{
			return false;
		}
		Player->GetCharacterMovement()->GravityScale = 0.f;
		Dragon->GetCharacterMovement()->GravityScale = 0.f;
		UAbilitySystemComponent* PlayerASC = Player->GetAbilitySystemComponent();
		PlayerASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), PlayerHP);
		PlayerASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), PlayerHP);

		// Both stand on the dragon's ground.
		const FVector Level = FRotator(0.f, Angle, 0.f).Vector() * Distance;
		const FVector Location(Level.X, Level.Y, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		Player->SetActorLocation(Location);
		if (!Test.TestTrue(TEXT("The attack starts"), Dragon->GetCombat()->StartAttack(Player, &Attack)))
		{
			return false;
		}

		float HP = PlayerHP;
		for (int32 Frame = 0; Frame < 600; ++Frame)
		{
			// The bodies do not push the player in this test.
			Player->SetActorLocation(Location);
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
			if (!AnimInstance->Montage_IsPlaying(Attack.Montage))
			{
				OutRun.Travel = Dragon->GetActorLocation();
				return true;
			}
			const float Position = AnimInstance->Montage_GetPosition(Attack.Montage);
			OutRun.LargestTurn = FMath::Max(OutRun.LargestTurn, FMath::Abs(FRotator::NormalizeAxis(Dragon->GetActorRotation().Yaw)));
			if (Flame.Contains(Position))
			{
				const FVector Middle = Dragon->GetMesh()->GetSocketTransform(Projectile.SpawnBone).TransformVectorNoScale(Projectile.SpawnDirection.GetSafeNormal());
				const FVector Confirmed = Dragon->GetMesh()->GetSocketTransform(MuzzleSocket).TransformVectorNoScale(ConfirmedFlame);
				OutRun.HighestFlame = FMath::Max(OutRun.HighestFlame, FMath::RadiansToDegrees(FMath::Asin(Middle.Z)));
				OutRun.FlameError = FMath::Max(OutRun.FlameError, DegreesBetween(Middle, Confirmed));
				++OutRun.FlameFrames;
			}
			const float NewHP = PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
			if (NewHP < HP)
			{
				OutRun.HitTimes.Add(Position);
			}
			HP = NewHP;
		}
		Test.AddError(TEXT("The jump did not end"));
		return false;
	}
}

bool FBFDragonBackJumpBreathSourceTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonBackJumpBreathTestData;

	BFDragonFlameTest::ExpectFlameAndHitsShareOrigin(*this, CuePath, ProjectilePath, BFGameplayTags::GameplayCue_Dragon_BackJumpBreath);
	const UBFBossProjectileDefinition* Projectile = LoadObject<UBFBossProjectileDefinition>(nullptr, ProjectilePath);
	if (!Projectile)
	{
		return false;
	}
	const auto Line = [Projectile](int32 Index)
	{
		return BFBossProjectileRules::FanDirection(Projectile->SpawnDirection, Projectile->FanSide, Projectile->FanDegrees, Index, Projectile->FanCount);
	};
	const double Width = DegreesBetween(Line(0), Line(Projectile->FanCount - 1));
	TestTrue(FString::Printf(TEXT("The outer lines are %.2f degrees apart"), Width), FMath::IsNearlyEqual(Width, double(ConfirmedWidth), 0.1));
	return true;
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

	struct FSpot
	{
		float Distance;
		float Angle;
	};
	const FSpot Spots[] = { { 0.f, 0.f }, { 200.f, 0.f }, { 400.f, 0.f }, { 600.f, 0.f }, { 800.f, 0.f }, { 950.f, 0.f }, { 600.f, 30.f }, { 600.f, -30.f }, { 950.f, 30.f }, { 950.f, -30.f },
		{ 400.f, 90.f }, { 400.f, -90.f }, { 400.f, 180.f } };
	for (const FSpot& Spot : Spots)
	{
		FJumpRun Run;
		if (!PlayJump(*this, *Attack, *Projectile, Flame, Spot.Distance, Spot.Angle, Run))
		{
			return false;
		}
		AddInfo(FString::Printf(TEXT("%.0f cm, %.0f degrees: %d hits, the first at %.2f s"), Spot.Distance, Spot.Angle, Run.HitTimes.Num(), Run.HitTimes.IsEmpty() ? -1.f : Run.HitTimes[0]));
		TestEqual(FString::Printf(TEXT("Hits on a player %.0f cm away at %.0f degrees"), Spot.Distance, Spot.Angle), Run.HitTimes.Num(), 1);
		if (Spot.Distance == 0.f)
		{
			AddInfo(FString::Printf(TEXT("Middle line at most %.1f degrees above level and %.2f degrees from the confirmed flame; travel %s, turn %.2f"), Run.HighestFlame, Run.FlameError,
				*Run.Travel.ToCompactString(), Run.LargestTurn));
			TestTrue(TEXT("The flame was seen"), Run.FlameFrames > 60);
			TestTrue(FString::Printf(TEXT("The flame never rises above level (%.1f degrees)"), Run.HighestFlame), Run.HighestFlame < 0.0);
			TestTrue(FString::Printf(TEXT("The flame keeps within 2 degrees of the confirmed one (%.2f)"), Run.FlameError), Run.FlameError <= 2.0);
			TestTrue(FString::Printf(TEXT("The dragon jumps 24.5 m straight back (%s)"), *Run.Travel.ToCompactString()),
				FMath::IsNearlyEqual(Run.Travel.X, -2450.0, 10.0) && FMath::Abs(Run.Travel.Y) < 5.0);
			TestTrue(FString::Printf(TEXT("The dragon does not turn (%.2f degrees)"), Run.LargestTurn), Run.LargestTurn < 0.1f);
		}
	}
	return true;
}

bool FBFDragonBackJumpBreathRecoveryTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonBackJumpBreathTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestNotNull(TEXT("The attack has a montage"), Attack->Montage.Get()))
	{
		return false;
	}
	// The last forefoot lands at frame 88 of 24 frames a second.
	constexpr float LandAt = 88.f / 24.f;
	const FFloatInterval Flame = FindFlame(*Attack->Montage);
	TestTrue(FString::Printf(TEXT("The flame ends (%.3f s) before the dragon stands (%.3f s)"), Flame.Max, LandAt), Flame.Max > 0.f && Flame.Max < LandAt);
	const float Rest = Attack->Montage->GetPlayLength() - LandAt;
	TestTrue(FString::Printf(TEXT("The dragon rests at least 1.2 s after it lands (%.3f s)"), Rest), Rest >= 1.2f);
	return true;
}

#endif
