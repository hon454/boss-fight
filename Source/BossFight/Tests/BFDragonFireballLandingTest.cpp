#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Combat/BFAttackDefinition.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NiagaraSystem.h"
#include "NiagaraTypes.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFireballLandingReachTest, "BossFight.Dragon.FireballLanding.HitsInFrontOnce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFireballLandingFacingTest, "BossFight.Dragon.FireballLanding.StopsTurningBeforeLanding",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonFireballLandingDustTest, "BossFight.Dragon.FireballLanding.DustFillsHitArea",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonFireballLandingTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_RearingFireballs.DA_Dragon_Attack_RearingFireballs");
	const TCHAR* const DustPath = TEXT("/Game/_BossFight/Dragon/FX/NS_Dragon_LandingDust.NS_Dragon_LandingDust");
	const TCHAR* const PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
	const FName EndSection = TEXT("End");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float PlayerHP = 100000.f;
	// Times in the End section. The first forepaw lands at 2.12 s, the second at 2.33 s.
	constexpr float StartAt = 1.f;
	constexpr float TurningEndsBy = 1.95f;
	constexpr float SecondForepawLands = 2.33f;
	constexpr float StopAt = 2.8f;

	struct FPlace
	{
		float Distance = 0.f;
		// Degrees from the dragon's facing; positive is its right.
		float Angle = 0.f;
		int32 Hits = 0;
	};

	struct FLandingRun
	{
		int32 Hits = 0;
		float YawWhenTurningEnds = 0.f;
		float YawAtLanding = 0.f;
		float YawAtStart = 0.f;
	};

	bool PlayLanding(FAutomationTestBase& Test, const UBFBossAttackDefinition& Attack, const FPlace& Place, FLandingRun& OutRun)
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
		const FVector Level = FRotator(0.f, Place.Angle, 0.f).Vector() * Place.Distance;
		const FVector Location(Level.X, Level.Y, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		Player->SetActorLocation(Location);
		if (!Test.TestTrue(TEXT("The attack starts"), Dragon->GetCombat()->StartAttack(Player, &Attack)))
		{
			return false;
		}
		const float EndStart = Attack.Montage->GetAnimCompositeSection(Attack.Montage->GetSectionIndex(EndSection)).GetTime();
		AnimInstance->Montage_SetPosition(Attack.Montage, EndStart + StartAt);
		OutRun.YawAtStart = Dragon->GetActorRotation().Yaw;

		float HP = PlayerHP;
		for (int32 Frame = 0; Frame < 300; ++Frame)
		{
			Player->SetActorLocation(Location);
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
			const float NewHP = PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
			OutRun.Hits += NewHP < HP ? 1 : 0;
			HP = NewHP;
			const float Position = AnimInstance->Montage_GetPosition(Attack.Montage) - EndStart;
			if (Position <= TurningEndsBy)
			{
				OutRun.YawWhenTurningEnds = Dragon->GetActorRotation().Yaw;
			}
			if (Position <= SecondForepawLands)
			{
				OutRun.YawAtLanding = Dragon->GetActorRotation().Yaw;
			}
			if (Position >= StopAt)
			{
				return true;
			}
		}
		Test.AddError(TEXT("The landing did not play to its end"));
		return false;
	}
}

bool FBFDragonFireballLandingReachTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonFireballLandingTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestNotNull(TEXT("The landing has a hit"), Attack->HitAttack.Get()))
	{
		return false;
	}
	TestTrue(TEXT("The landing staggers"), Attack->HitAttack->HitGrade == EBFHitGrade::Stagger);

	// A body that does not turn keeps the player at the angle of the case.
	UBFBossAttackDefinition* Planted = DuplicateObject<UBFBossAttackDefinition>(Attack, GetTransientPackage());
	Planted->TrackingRate = 0.f;
	const TArray<FPlace> Places = {
		{ 200.f, 0.f, 1 }, { 400.f, 0.f, 1 }, { 600.f, 0.f, 1 }, { 800.f, 0.f, 1 }, { 1000.f, 0.f, 1 },
		{ 500.f, -45.f, 1 }, { 900.f, -45.f, 1 }, { 500.f, 45.f, 1 }, { 700.f, 45.f, 1 }, { 900.f, 45.f, 1 },
		{ 1200.f, 0.f, 0 }, { 1500.f, 0.f, 0 } };
	for (const FPlace& Place : Places)
	{
		FLandingRun Run;
		if (PlayLanding(*this, *Planted, Place, Run))
		{
			TestEqual(FString::Printf(TEXT("Hits on a player %.0f cm away at %.0f degrees"), Place.Distance, Place.Angle), Run.Hits, Place.Hits);
		}
	}
	return true;
}

bool FBFDragonFireballLandingFacingTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonFireballLandingTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	FLandingRun Run;
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !PlayLanding(*this, *Attack, { 800.f, 60.f, 0 }, Run))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("The body turns toward the player before that (%.2f degrees)"), Run.YawWhenTurningEnds - Run.YawAtStart), Run.YawWhenTurningEnds - Run.YawAtStart > 1.f);
	TestEqual(TEXT("The body keeps its facing while the forepaws land"), Run.YawAtLanding, Run.YawWhenTurningEnds, 0.01f);
	return true;
}

bool FBFDragonFireballLandingDustTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonFireballLandingTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	const UNiagaraSystem* Dust = LoadObject<UNiagaraSystem>(nullptr, DustPath);
	const UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerClassPath);
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestNotNull(TEXT("The dust loads"), Dust) || !TestNotNull(TEXT("The player's class loads"), PlayerClass))
	{
		return false;
	}
	const FBFBoneSweepShape* Wave = Attack->Shapes.FindByPredicate([](const FBFBoneSweepShape& Shape) { return Shape.Bone == TEXT("Root"); });
	if (!TestNotNull(TEXT("The attack has a shape on Root"), Wave) || !TestTrue(TEXT("It is a capsule on Root"), Wave->EndBone == TEXT("Root")))
	{
		return false;
	}
	const auto TestDustValue = [this, Dust](const TCHAR* Name, float Expected)
	{
		const FNiagaraVariable Variable(FNiagaraTypeDefinition::GetFloatDef(), Name);
		const uint8* Data = Dust->GetExposedParameters().GetParameterData(Variable);
		if (TestNotNull(FString::Printf(TEXT("The dust has %s"), Name), Data))
		{
			float Value = 0.f;
			FMemory::Memcpy(&Value, Data, sizeof(Value));
			TestEqual(FString::Printf(TEXT("%s of the dust"), Name), Value, Expected, 0.1f);
		}
	};
	// Root has +Y ahead and X to the side. The player is hit when the edge of the capsule body is in the shape.
	const float PlayerRadius = PlayerClass->GetDefaultObject<ABFPlayerCharacter>()->GetCapsuleComponent()->GetScaledCapsuleRadius();
	TestDustValue(TEXT("User.Radius"), Wave->Radius + PlayerRadius);
	TestDustValue(TEXT("User.HalfLength"), FMath::Abs(Wave->Offset.X - Wave->EndOffset.X) / 2.f);
	TestDustValue(TEXT("User.Ahead"), (Wave->Offset.Y + Wave->EndOffset.Y) / 2.f);
	return true;
}

#endif
