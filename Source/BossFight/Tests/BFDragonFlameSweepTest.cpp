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
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Combat/BFAttackDefinition.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/BFDragonFlameTest.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFlameSweepReachTest, "BossFight.Dragon.FlameSweep.HitsRightSideOnce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFlameSweepSourceTest, "BossFight.Dragon.FlameSweep.FlameAndHitsShareOrigin",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonFlameSweepTestData
{
	const TCHAR* const ProjectilePath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Projectile_FlameSweep.DA_Dragon_Projectile_FlameSweep");
	const TCHAR* const CuePath = TEXT("/Game/_BossFight/Dragon/Cues/GC_Dragon_FlameSweep.GC_Dragon_FlameSweep_C");
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_FlameSweep.DA_Dragon_Attack_FlameSweep");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float PlayerHP = 100000.f;
	// The last flame leaves at 5.66 s and flies for 0.63 s.
	constexpr float StopAt = 6.4f;

	struct FSweepRun
	{
		int32 Hits = 0;
		float HitAt = -1.f;
	};

	bool PlaySweep(FAutomationTestBase& Test, const UBFBossAttackDefinition& Attack, float Distance, float Angle, FSweepRun& OutRun)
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
			Player->SetActorLocation(Location);
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
			const float Position = AnimInstance->Montage_GetPosition(Attack.Montage);
			const float NewHP = PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
			if (NewHP < HP)
			{
				++OutRun.Hits;
				OutRun.HitAt = Position;
			}
			HP = NewHP;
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
	for (const float Distance : { 1600.f, 1700.f, 2200.f })
	{
		float PreviousHitAt = 0.f;
		for (const float Angle : { 30.f, 45.f, 60.f, 75.f })
		{
			FSweepRun Run;
			if (!PlaySweep(*this, *Attack, Distance, Angle, Run))
			{
				return false;
			}
			AddInfo(FString::Printf(TEXT("%.0f cm, %.0f degrees: %d hits, the last at %.2f s"), Distance, Angle, Run.Hits, Run.HitAt));
			TestEqual(FString::Printf(TEXT("Hits on a player %.0f cm away at %.0f degrees"), Distance, Angle), Run.Hits, 1);
			TestTrue(FString::Printf(TEXT("The flame goes to the dragon's right: %.0f cm, %.0f degrees at %.2f s after %.2f s"), Distance, Angle, Run.HitAt, PreviousHitAt), Run.HitAt > PreviousHitAt);
			PreviousHitAt = Run.HitAt;
		}
	}
	// The flame stays on the left for over a second.
	for (const float Distance : { 1600.f, 1900.f, 2200.f })
	{
		for (const float Angle : { -35.f, -50.f, -65.f })
		{
			FSweepRun Run;
			if (!PlaySweep(*this, *Attack, Distance, Angle, Run))
			{
				return false;
			}
			AddInfo(FString::Printf(TEXT("%.0f cm, %.0f degrees: %d hits, the last at %.2f s"), Distance, Angle, Run.Hits, Run.HitAt));
			TestTrue(FString::Printf(TEXT("A player %.0f cm away at %.0f degrees is not hit twice (%d hits)"), Distance, Angle, Run.Hits), Run.Hits <= 1);
		}
	}
	for (const float Angle : { -60.f, -30.f, 0.f, 30.f, 60.f })
	{
		FSweepRun Run;
		constexpr float InsideDistance = 900.f;
		if (PlaySweep(*this, *Attack, InsideDistance, Angle, Run))
		{
			TestEqual(FString::Printf(TEXT("Hits on a player %.0f cm away at %.0f degrees"), InsideDistance, Angle), Run.Hits, 0);
		}
	}
	return true;
}

bool FBFDragonFlameSweepSourceTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonFlameSweepTestData;

	BFDragonFlameTest::ExpectFlameAndHitsShareOrigin(*this, CuePath, ProjectilePath, BFGameplayTags::GameplayCue_Dragon_FlameSweep);
	return true;
}

#endif
