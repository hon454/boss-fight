#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossDeathFallRules.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackDefinition.h"
#include "Components/StateTreeAIComponent.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossDeathFallRulesTest, "BossFight.Dragon.DeathFall.Rules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossDeathFallHitStopTest, "BossFight.Dragon.DeathFall.HitStopLeavesTheHeight",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FBFBossDeathFallRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFBossDeathFallRules;

	TestTrue(TEXT("With every foot high it is in the air"), IsInTheAir({ 150.f, 300.f, 101.f, 100.f }, 100.f));
	TestFalse(TEXT("One foot near the floor is enough to stand"), IsInTheAir({ 150.f, 300.f, 99.f, 700.f }, 100.f));
	TestFalse(TEXT("Without feet it is not in the air"), IsInTheAir({}, 100.f));

	TestEqual(TEXT("A fast rise is limited"), GetStartUpSpeed(2000.f, 800.f), 800.f);
	TestEqual(TEXT("A slow rise is kept"), GetStartUpSpeed(300.f, 800.f), 300.f);
	TestEqual(TEXT("A dive keeps its speed"), GetStartUpSpeed(-2500.f, 800.f), -2500.f);

	const FBFBossDeathFallStep High = Advance(1000.f, 200.f, -1000.f, 400.f, 0.1f);
	TestEqual(TEXT("Gravity takes the speed down"), High.UpSpeed, 100.f, UE_KINDA_SMALL_NUMBER);
	TestEqual(TEXT("The body goes on with that speed"), High.Height, 1010.f, UE_KINDA_SMALL_NUMBER);
	TestEqual(TEXT("The pose is raised to the body"), High.Lift, 610.f, UE_KINDA_SMALL_NUMBER);
	const FBFBossDeathFallStep Low = Advance(410.f, -1500.f, -1000.f, 400.f, 0.1f);
	TestEqual(TEXT("A pose above the falling body is not pulled down"), Low.Lift, 0.f);

	TestFalse(TEXT("A raised pose has not landed"), HasLanded(10.f, false));
	TestFalse(TEXT("A pose of the jump has not landed, also without a lift"), HasLanded(0.f, true));
	TestTrue(TEXT("A pose of the floor without a lift has landed"), HasLanded(0.f, false));
	return true;
}

namespace BFBossDeathFallTestData
{
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float SwordReach = 110.f;
	constexpr float MinAirHeight = 700.f;

	enum class ECut : uint8
	{
		None,
		IntoTheLanding,
		BeforeARetry
	};

	void Tick(FBFTestWorld& World, float Seconds = TickSeconds)
	{
		++GFrameCounter;
		World.Get()->Tick(LEVELTICK_All, Seconds);
	}

	float GetHeight(const USkeletalMeshComponent& Mesh, FName Bone)
	{
		return Mesh.GetBoneLocation(Bone).Z - Mesh.GetComponentLocation().Z;
	}

	int32 ToFrames(float Seconds)
	{
		return FMath::RoundToInt32(Seconds / TickSeconds);
	}

	struct FDeathScene
	{
		ABFPlayerCharacter* Player = nullptr;
		ABFBossCharacter* Dragon = nullptr;
		const UBFBossAttackDefinition* Jump = nullptr;
	};

	// The dragon starts the jump at the origin. Its tree is stopped.
	bool StartJump(FAutomationTestBase& Test, FBFTestWorld& World, FDeathScene& Scene)
	{
		UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, BFTestWorldData::PlayerBlueprintClassPath);
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C"));
		Scene.Jump = LoadObject<UBFBossAttackDefinition>(nullptr, TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_BackJumpBreath.DA_Dragon_Attack_BackJumpBreath"));
		if (!Test.TestNotNull(TEXT("The player loads"), PlayerClass) || !Test.TestNotNull(TEXT("The dragon loads"), DragonClass) || !Test.TestNotNull(TEXT("The jump loads"), Scene.Jump))
		{
			return false;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Scene.Player = World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform(FRotator(0.f, 180.f, 0.f), FVector(1400.f, 0.f, 0.f)), Params);
		if (!Test.TestNotNull(TEXT("The player spawns"), Scene.Player) || !Test.TestTrue(TEXT("The floor spawns"), World.StandOnFloor(*Scene.Player)))
		{
			return false;
		}
		const float Floor = Scene.Player->GetActorLocation().Z - Scene.Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		Params.CustomPreSpawnInitialization = [](AActor* Actor)
		{
			ABFBossCharacter* Boss = CastChecked<ABFBossCharacter>(Actor);
			Boss->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
			Boss->bStartAIOnBeginPlay = false;
		};
		constexpr float FloorGap = 2.f;
		const float HalfHeight = GetDefault<ABFBossCharacter>(DragonClass)->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		Scene.Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform(FVector(0.f, 0.f, Floor + HalfHeight + FloorGap)), Params);
		if (!Test.TestNotNull(TEXT("The dragon spawns"), Scene.Dragon) || !Test.TestNotNull(TEXT("The dragon has a tree"), Scene.Dragon->GetStateTreeAI()))
		{
			return false;
		}
		Scene.Dragon->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Scene.Player->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		constexpr int32 SettleFrames = 30;
		for (int32 Frame = 0; Frame < SettleFrames; ++Frame)
		{
			Tick(World);
		}
		return Test.TestTrue(TEXT("The jump starts"), Scene.Dragon->GetCombat()->StartAttack(Scene.Player, Scene.Jump));
	}
}

// The shake of a hit stop and the fall both move the dragon's mesh, and a dragon in the air always dies by a hit.
bool FBFBossDeathFallHitStopTest::RunTest(const FString& Parameters)
{
	using namespace BFBossDeathFallTestData;

	const UBFAttackDefinition* Slash = LoadObject<UBFAttackDefinition>(nullptr, TEXT("/Game/_BossFight/Player/Data/DA_Player_AttackLight_1.DA_Player_AttackLight_1"));
	if (!TestTrue(TEXT("The slash loads with its montage"), Slash && Slash->Montage))
	{
		return false;
	}
	// The sword reaches the head only where it hangs low while the body is in the air. A jump without an attack shows where it is lowest.
	FVector HeadAtHit = FVector::ZeroVector;
	int32 HitFrame = INDEX_NONE;
	{
		FBFTestWorld World;
		FDeathScene Scene;
		if (!StartJump(*this, World, Scene))
		{
			return false;
		}
		const USkeletalMeshComponent& Mesh = *Scene.Dragon->GetMesh();
		const int32 JumpFrames = ToFrames(Scene.Jump->Montage->GetPlayLength());
		for (int32 Frame = 0; Frame < JumpFrames; ++Frame)
		{
			Tick(World);
			const FVector Head = Mesh.GetBoneLocation(TEXT("Head"));
			if (GetHeight(Mesh, TEXT("Pelvis")) > MinAirHeight && (HitFrame == INDEX_NONE || Head.Z < HeadAtHit.Z))
			{
				HitFrame = Frame;
				HeadAtHit = Head;
			}
		}
	}
	const int32 SwingFrame = HitFrame - ToFrames((UBFBossAttackAbility::FindFirstHitWindowStart(*Slash->Montage) - Slash->MontageStartSeconds) / Slash->PlayRate);
	if (!TestTrue(FString::Printf(TEXT("The jump leaves time to swing before the head hangs lowest in the air (frame %d)"), HitFrame), SwingFrame >= 0))
	{
		return false;
	}

	for (const ECut Cut : { ECut::None, ECut::IntoTheLanding, ECut::BeforeARetry })
	{
		const TCHAR* Name = Cut == ECut::None ? TEXT("One hit") : Cut == ECut::IntoTheLanding ? TEXT("Cut again as it lands") : TEXT("Cut again before a retry");
		FBFTestWorld World;
		FDeathScene Scene;
		if (!StartJump(*this, World, Scene))
		{
			return false;
		}
		UAbilitySystemComponent* DragonASC = Scene.Dragon->GetAbilitySystemComponent();
		const USkeletalMeshComponent* Mesh = Scene.Dragon->GetMesh();
		const FVector MeshPlace = Mesh->GetRelativeLocation();
		const auto GetLift = [Mesh, &MeshPlace]() { return Mesh->GetRelativeLocation().Z - MeshPlace.Z; };
		const auto IsDead = [DragonASC]() { return DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead); };
		DragonASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), 1.f);
		// The fire of the breath would break the slash. Before the fire only two frames bring the sword to the head, too few to rely on.
		Scene.Player->GetAbilitySystemComponent()->AddLooseGameplayTag(BFGameplayTags::State_IFrames);
		const int32 JumpFrames = ToFrames(Scene.Jump->Montage->GetPlayLength());
		for (int32 Frame = 0; Frame < JumpFrames && !IsDead(); ++Frame)
		{
			if (Frame == SwingFrame)
			{
				Scene.Player->SetActorLocationAndRotation(FVector(HeadAtHit.X - SwordReach, HeadAtHit.Y, Scene.Player->GetActorLocation().Z), FRotator::ZeroRotator, false, nullptr, ETeleportType::TeleportPhysics);
				Scene.Player->InputTagPressed(BFGameplayTags::InputTag_Attack_Light);
				Scene.Player->InputTagReleased(BFGameplayTags::InputTag_Attack_Light);
			}
			Tick(World);
		}
		const float DeathHeight = GetHeight(*Mesh, TEXT("Pelvis"));
		if (!TestTrue(FString::Printf(TEXT("%s: the sword kills it in the air (pelvis %.0f cm)"), Name, DeathHeight), IsDead() && DeathHeight > MinAirHeight))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s: the hit stops the dragon"), Name), Scene.Dragon->CustomTimeDilation < 1.f);
		// The tree of a dead dragon goes to Dead, which plays the death.
		Scene.Dragon->GetStateTreeAI()->StartLogic();

		const auto HitStop = [&Scene, DragonASC, Slash]()
		{
			FGameplayCueParameters Cue;
			Cue.SourceObject = Slash;
			Cue.Instigator = Scene.Player;
			Cue.EffectCauser = Scene.Player;
			DragonASC->ExecuteGameplayCue(BFGameplayTags::GameplayCue_HitStop, Cue);
		};
		constexpr float MaxFallSeconds = 3.f;
		constexpr float FirstFallSeconds = 0.5f;
		constexpr float MinFallLift = 300.f;
		float Seconds = 0.f;
		for (; Seconds < FirstFallSeconds; Seconds += TickSeconds)
		{
			Tick(World);
		}
		TestTrue(FString::Printf(TEXT("%s: the fall goes on after the hit stop (%.0f cm up)"), Name, GetLift()), GetLift() > MinFallLift);
		if (Cut == ECut::BeforeARetry)
		{
			HitStop();
			Tick(World);
			TestTrue(FString::Printf(TEXT("%s: the retry comes in the hit stop"), Name), Scene.Dragon->CustomTimeDilation < 1.f);
			Scene.Dragon->ResetForRetry();
		}
		if (Cut == ECut::IntoTheLanding)
		{
			// In a hit stop the dragon falls some 4 cm, so the cut has to come just above the floor.
			constexpr float SlowFromLift = 60.f;
			constexpr float CutLift = 2.f;
			constexpr float FineSeconds = 1.f / 1200.f;
			for (; GetLift() > CutLift && Seconds < MaxFallSeconds; Seconds += FineSeconds)
			{
				Tick(World, GetLift() > SlowFromLift ? TickSeconds : FineSeconds);
			}
			TestTrue(FString::Printf(TEXT("%s: it is still in the air at the cut (%.2f cm up)"), Name, GetLift()), GetLift() > 0.);
			HitStop();
			const auto IsStopped = [&Scene]() { return Scene.Dragon->CustomTimeDilation < 1.f; };
			for (Seconds = 0.f; Seconds < MaxFallSeconds && IsStopped() && !FMath::IsNearlyZero(GetLift(), UE_KINDA_SMALL_NUMBER); Seconds += TickSeconds)
			{
				Tick(World);
			}
			TestTrue(FString::Printf(TEXT("%s: it lands in the hit stop (%.2f cm up)"), Name, GetLift()), IsStopped() && FMath::IsNearlyZero(GetLift(), UE_KINDA_SMALL_NUMBER));
		}
		for (Seconds = 0.f; Seconds < MaxFallSeconds; Seconds += TickSeconds)
		{
			Tick(World);
		}
		TestTrue(FString::Printf(TEXT("%s: the hit stop is over"), Name), FMath::IsNearlyEqual(Scene.Dragon->CustomTimeDilation, 1.f));
		TestTrue(FString::Printf(TEXT("%s: the mesh is back in its place (%s, was %s)"), Name, *Mesh->GetRelativeLocation().ToString(), *MeshPlace.ToString()), Mesh->GetRelativeLocation().Equals(MeshPlace, UE_KINDA_SMALL_NUMBER));
		Scene.Dragon->GetStateTreeAI()->StopLogic(TEXT("Test end"));
	}
	return true;
}

#endif
