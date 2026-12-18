#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/SkeletalMeshComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossLocomotionRules.h"
#include "Boss/BFBossLocomotionSettings.h"
#include "Components/StateTreeAIComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFBoneSweepShape.h"
#include "Combat/BFHitSweepComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossAttackHitsOncePerWindowTest, "BossFight.Dragon.Attack.HitsOncePerWindow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossAttackTrackingOffTest, "BossFight.Dragon.Attack.TrackingOff",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossAttackTrackAndLockTest, "BossFight.Dragon.Attack.TrackAndLock",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossAttackHitsAtThirtyFpsTest, "BossFight.Dragon.Attack.HitsAtFastestSegmentAt30fps",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSwordHitsDragonTest, "BossFight.Dragon.SwordHitsBody",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossOutOfHPTest, "BossFight.Dragon.OutOfHP",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossTurnTargetLockTest, "BossFight.Dragon.Turn.TargetFixedAtStart",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossTurnClipByAngleTest, "BossFight.Dragon.Turn.ClipByAngle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossWindowHitAttackRulesTest, "BossFight.Dragon.Attack.WindowHitAttackChoice",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossDamagePerWindowTest, "BossFight.Dragon.Attack.DamagePerWindow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossStartAIOnBeginPlayTest, "BossFight.Dragon.AI.StartOnBeginPlay",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossDeadStateTest, "BossFight.Dragon.AI.DeadState",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFBossCombatTestData
{
	const TCHAR* DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* ClawSwipeAttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_RightClawSwipe.DA_Dragon_Attack_RightClawSwipe");
	const TCHAR* SwipeAttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_TailSwipeDouble.DA_Dragon_Attack_TailSwipeDouble");
	const FVector TargetLocation(1000.f, 0.f, 0.f);
	constexpr float TargetHP = 10000.f;
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float Tolerance = 0.01f;

	struct FBossCombatScene
	{
		ABFBossCharacter* Dragon = nullptr;
		ABFTrainingDummy* Target = nullptr;
		const UBFBossAttackDefinition* ClawSwipe = nullptr;
		UAbilitySystemComponent* DragonASC = nullptr;
		UAbilitySystemComponent* TargetASC = nullptr;
		UBFBossCombatComponent* Combat = nullptr;
		UBFBossLocomotionComponent* Locomotion = nullptr;
	};

	// Spawns the dragon with its StateTree stopped, so every action in the test comes from the test.
	bool SpawnScene(FAutomationTestBase& Test, FBFTestWorld& World, FBossCombatScene& Scene)
	{
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		Scene.ClawSwipe = LoadObject<UBFBossAttackDefinition>(nullptr, ClawSwipeAttackPath);
		if (!Test.TestNotNull(TEXT("Dragon blueprint loads"), DragonClass) || !Test.TestNotNull(TEXT("Claw swipe attack loads"), Scene.ClawSwipe))
		{
			return false;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Scene.Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
		Scene.Target = World.Get()->SpawnActor<ABFTrainingDummy>(ABFTrainingDummy::StaticClass(), FTransform(TargetLocation), Params);
		if (!Test.TestNotNull(TEXT("Dragon spawns"), Scene.Dragon) || !Test.TestNotNull(TEXT("Target spawns"), Scene.Target))
		{
			return false;
		}
		Scene.Dragon->GetCharacterMovement()->GravityScale = 0.f;
		Scene.Dragon->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Scene.DragonASC = Scene.Dragon->GetAbilitySystemComponent();
		Scene.TargetASC = Scene.Target->GetAbilitySystemComponent();
		Scene.Combat = Scene.Dragon->FindComponentByClass<UBFBossCombatComponent>();
		Scene.Locomotion = Scene.Dragon->FindComponentByClass<UBFBossLocomotionComponent>();
		if (!Test.TestNotNull(TEXT("Dragon has a combat component"), Scene.Combat) || !Test.TestNotNull(TEXT("Dragon has a locomotion component"), Scene.Locomotion))
		{
			return false;
		}
		Scene.TargetASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), TargetHP);
		Scene.TargetASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), TargetHP);
		return true;
	}

	// A spawned dragon has no controller by default. A placed one is possessed before its BeginPlay; this makes the spawned one the same.
	void PrepareDragonAI(AActor& Actor, bool bStartAI)
	{
		ABFBossCharacter& Dragon = *CastChecked<ABFBossCharacter>(&Actor);
		Dragon.AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
		Dragon.bStartAIOnBeginPlay = bStartAI;
	}

	void Tick(FBFTestWorld& World)
	{
		++GFrameCounter;
		World.Get()->Tick(LEVELTICK_All, TickSeconds);
	}

	bool IsAttackAbilityActive(const UAbilitySystemComponent& ASC)
	{
		const FGameplayAbilitySpec* Spec = ASC.GetActivatableAbilities().FindByPredicate([](const FGameplayAbilitySpec& Candidate) { return Candidate.Ability && Candidate.Ability->IsA<UBFBossAttackAbility>(); });
		return Spec && Spec->IsActive();
	}

	void SendHit(AActor& Dragon, AActor& Target)
	{
		FGameplayEventData Payload;
		Payload.EventTag = BFGameplayTags::Event_Hit;
		Payload.Instigator = &Dragon;
		Payload.Target = &Target;
		UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(&Dragon, BFGameplayTags::Event_Hit, Payload);
	}

	void ApplyLethalDamage(UAbilitySystemComponent& ASC)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage(), TEXT("GE_TestLethal"));
		Effect->DurationPolicy = EGameplayEffectDurationType::Instant;
		FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
		Modifier.Attribute = UBFCombatAttributeSet::GetHPAttribute();
		Modifier.ModifierOp = EGameplayModOp::Override;
		Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(0.f));
		ASC.ApplyGameplayEffectToSelf(Effect, 1.f, ASC.MakeEffectContext());
	}
}

bool FBFBossAttackHitsOncePerWindowTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	FBFTestWorld World;
	FBossCombatScene Scene;
	if (!SpawnScene(*this, World, Scene))
	{
		return false;
	}
	UBFHitSweepComponent* HitSweep = Scene.Dragon->FindComponentByClass<UBFHitSweepComponent>();
	if (!TestNotNull(TEXT("Dragon has a hit sweep component"), HitSweep))
	{
		return false;
	}
	Tick(World);
	if (!TestTrue(TEXT("The claw swipe starts through the combat component"), Scene.Combat->StartAttack(Scene.Target, Scene.ClawSwipe)) || !TestTrue(TEXT("The attack ability is active"), IsAttackAbilityActive(*Scene.DragonASC)))
	{
		return false;
	}

	// The windows are opened by hand, not by a clip's notifies, so the test does not depend on where a clip's swings pass.
	const UAnimMontage* Montage = Scene.ClawSwipe->Montage;
	const auto HP = [&Scene]() { return Scene.TargetASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()); };
	HitSweep->BeginHitWindow(Montage, 1.f, 1.5f);
	SendHit(*Scene.Dragon, *Scene.Target);
	const float AfterFirst = HP();
	TestTrue(FString::Printf(TEXT("The first hit damages the target (HP %.2f)"), AfterFirst), AfterFirst < TargetHP - Tolerance);

	// The same window reports the same target again, as a single-window attack like the claw does.
	SendHit(*Scene.Dragon, *Scene.Target);
	TestEqual(TEXT("One hit window does not damage the target twice"), HP(), AfterFirst, Tolerance);

	// A second window of the same activation is a second swing: it damages the target again, once.
	HitSweep->EndHitWindow(Montage, 1.f);
	HitSweep->BeginHitWindow(Montage, 2.f, 2.5f);
	SendHit(*Scene.Dragon, *Scene.Target);
	const float AfterSecond = HP();
	TestTrue(FString::Printf(TEXT("The second window damages the target again (HP %.2f -> %.2f)"), AfterFirst, AfterSecond), AfterSecond < AfterFirst - Tolerance);
	TestEqual(TEXT("Each window deals the same damage"), AfterFirst - AfterSecond, TargetHP - AfterFirst, Tolerance);
	SendHit(*Scene.Dragon, *Scene.Target);
	TestEqual(TEXT("The second window does not damage the target twice"), HP(), AfterSecond, Tolerance);
	HitSweep->EndHitWindow(Montage, 2.f);

	// A second request while the claw is in flight is refused and leaves the claw running.
	TestFalse(TEXT("A second attack request during an attack is refused"), Scene.Combat->StartAttack(Scene.Target, Scene.ClawSwipe));
	TestTrue(TEXT("The first attack goes on after a refused second request"), IsAttackAbilityActive(*Scene.DragonASC));
	Scene.DragonASC->CancelAllAbilities();
	TestFalse(TEXT("The attack ability ends"), IsAttackAbilityActive(*Scene.DragonASC));
	if (!TestTrue(TEXT("A new activation starts"), Scene.Combat->StartAttack(Scene.Target, Scene.ClawSwipe)))
	{
		return false;
	}
	HitSweep->BeginHitWindow(Montage, 1.f, 1.5f);
	SendHit(*Scene.Dragon, *Scene.Target);
	TestTrue(FString::Printf(TEXT("A new activation damages the target again (HP %.2f)"), HP()), HP() < AfterSecond - Tolerance);
	return true;
}

bool FBFBossOutOfHPTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	FBFTestWorld World;
	FBossCombatScene Scene;
	if (!SpawnScene(*this, World, Scene))
	{
		return false;
	}
	Tick(World);
	if (!TestTrue(TEXT("The claw swipe starts with the StateTree stopped"), Scene.Combat->StartAttack(Scene.Target, Scene.ClawSwipe)))
	{
		return false;
	}
	Tick(World);
	TestTrue(TEXT("The attack is in flight before the dragon dies"), IsAttackAbilityActive(*Scene.DragonASC));

	ApplyLethalDamage(*Scene.DragonASC);
	TestEqual(TEXT("The dragon HP is zero"), Scene.DragonASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), 0.f, Tolerance);
	TestTrue(TEXT("The dragon carries State.Dead"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
	TestFalse(TEXT("No attack ability stays active without a StateTree"), IsAttackAbilityActive(*Scene.DragonASC));
	TestFalse(TEXT("State.Attack is gone"), Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack));

	TestFalse(TEXT("A dead dragon refuses an attack request"), Scene.Combat->StartAttack(Scene.Target, Scene.ClawSwipe));
	TestFalse(TEXT("No attack ability starts after death"), IsAttackAbilityActive(*Scene.DragonASC));

	const FVector BehindTarget(-1000.f, 0.f, 0.f);
	Scene.Target->SetActorLocation(BehindTarget);
	TestTrue(TEXT("A dead dragon refuses a turn request"), Scene.Locomotion->TurnToward(Scene.Target) == EBFBossMoveResult::Busy);
	Scene.Target->SetActorLocation(TargetLocation * 5.f);
	TestTrue(TEXT("A dead dragon refuses an approach request"), Scene.Locomotion->MoveToward(Scene.Target, 100.f) == EBFBossMoveResult::Busy);

	// The refusals above must come from State.Dead, not from a montage still blending out.
	Scene.DragonASC->RemoveLooseGameplayTag(BFGameplayTags::State_Dead);
	TestFalse(TEXT("Without State.Dead the approach request is accepted"), Scene.Locomotion->MoveToward(Scene.Target, 100.f) == EBFBossMoveResult::Busy);
	Scene.Target->SetActorLocation(BehindTarget);
	TestFalse(TEXT("Without State.Dead the turn request is accepted"), Scene.Locomotion->TurnToward(Scene.Target) == EBFBossMoveResult::Busy);
	return true;
}

bool FBFBossAttackTrackAndLockTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	FBFTestWorld World;
	FBossCombatScene Scene;
	if (!SpawnScene(*this, World, Scene))
	{
		return false;
	}
	// Tracking turns through the AI controller's focus; a spawned actor in a test world has none yet.
	Scene.Dragon->SpawnDefaultController();
	if (!TestNotNull(TEXT("Dragon has an AI controller"), Scene.Dragon->GetController()))
	{
		return false;
	}
	// Target 40 degrees to the right: the claw must turn toward it, then hold still from the lock.
	Scene.Target->SetActorLocation(FVector(766.f, 643.f, 0.f));
	UAnimInstance* AnimInstance = Scene.Dragon->GetMesh()->GetAnimInstance();
	const UAnimMontage* Montage = Scene.ClawSwipe->Montage;
	const float LockAt = BFBossLocomotionRules::FacingLockTime(UBFBossAttackAbility::FindFirstHitWindowStart(*Montage), Scene.ClawSwipe->FacingLockLead);
	const float StartYaw = Scene.Dragon->GetActorRotation().Yaw;
	if (!TestNotNull(TEXT("Dragon has an anim instance"), AnimInstance) || !TestTrue(TEXT("The claw swipe starts"), Scene.Combat->StartAttack(Scene.Target, Scene.ClawSwipe)))
	{
		return false;
	}

	// The same hitstop the verification measured: dilation 0.05 for 0.05 s, at montage 0.8 s, before the lock.
	constexpr float HitStopAt = 0.8f;
	constexpr int32 HitStopFrames = 3;
	int32 HitStopFramesLeft = -1;
	float LockedPosition = -1.f;
	float LockedYaw = 0.f;
	float MaxYawChangeAfterLock = 0.f;
	// The dragon's own clock (world time times its dilation) up to the lock, for the tracking speed.
	float DragonSecondsToLock = 0.f;
	FString YawRecord;
	for (int32 Frame = 0; Frame < 600 && IsAttackAbilityActive(*Scene.DragonASC); ++Frame)
	{
		const float Position = AnimInstance->Montage_GetPosition(Montage);
		if (HitStopFramesLeft < 0 && Position >= HitStopAt)
		{
			HitStopFramesLeft = HitStopFrames;
			Scene.Dragon->CustomTimeDilation = 0.05f;
		}
		else if (HitStopFramesLeft > 0 && --HitStopFramesLeft == 0)
		{
			Scene.Dragon->CustomTimeDilation = 1.f;
		}
		const float Dilation = Scene.Dragon->CustomTimeDilation;
		Tick(World);
		const float Yaw = Scene.Dragon->GetActorRotation().Yaw;
		YawRecord += FString::Printf(TEXT("%d:%.2f@%.3f "), Frame, Yaw, AnimInstance->Montage_GetPosition(Montage));
		if (LockedPosition < 0.f)
		{
			DragonSecondsToLock += TickSeconds * Dilation;
		}
		if (Scene.Locomotion->IsFacingLocked())
		{
			if (LockedPosition < 0.f)
			{
				LockedPosition = AnimInstance->Montage_GetPosition(Montage);
				LockedYaw = Yaw;
			}
			MaxYawChangeAfterLock = FMath::Max(MaxYawChangeAfterLock, FMath::Abs(FMath::FindDeltaAngleDegrees(LockedYaw, Yaw)));
		}
	}

	TestTrue(TEXT("The hitstop happened before the lock"), HitStopFramesLeft >= 0);
	TestTrue(TEXT("The facing locked"), LockedPosition >= 0.f);
	// One frame of montage time is the step between two checks.
	TestTrue(FString::Printf(TEXT("The lock waits for the montage lock position %.3f despite the hitstop (locked at %.4f)"), LockAt, LockedPosition),
		LockedPosition >= LockAt - UE_KINDA_SMALL_NUMBER && LockedPosition <= LockAt + 2.f * TickSeconds * Scene.ClawSwipe->PlayRate);
	TestTrue(FString::Printf(TEXT("Before the lock the dragon turned toward the target (%.2f -> %.2f)"), StartYaw, LockedYaw), FMath::FindDeltaAngleDegrees(StartYaw, LockedYaw) > 5.f);
	// The target stays outside the turn for the whole wind-up (40 degrees away, 30 deg/s for 1 s), so the dragon turns at the full tracking rate.
	const float TrackingRate = DragonSecondsToLock > 0.f ? FMath::FindDeltaAngleDegrees(StartYaw, LockedYaw) / DragonSecondsToLock : 0.f;
	const float SettingsRate = Scene.ClawSwipe->TrackingRate;
	TestTrue(FString::Printf(TEXT("Tracking turns at the claw's rate %.1f deg/s (measured %.2f over %.3f s)"), SettingsRate, TrackingRate, DragonSecondsToLock), FMath::Abs(TrackingRate - SettingsRate) <= SettingsRate * 0.05f);
	AddInfo(TEXT("Yaw per frame (frame:yaw@montage) ") + YawRecord);
	TestTrue(FString::Printf(TEXT("After the lock the yaw does not change (max %.4f)"), MaxYawChangeAfterLock), MaxYawChangeAfterLock <= Tolerance);
	return true;
}

namespace BFBossCombatTestData
{
	struct FYawSample
	{
		float Position = 0.f;
		float Yaw = 0.f;
	};

	// Plays Attack with the target at TargetBearing degrees from the dragon's facing and records the yaw until the first hit window.
	bool RecordWindUpYaw(FAutomationTestBase& Test, const UBFBossAttackDefinition& Attack, float TargetBearing, TArray<FYawSample>& OutSamples)
	{
		FBFTestWorld World;
		FBossCombatScene Scene;
		if (!SpawnScene(Test, World, Scene))
		{
			return false;
		}
		// Tracking turns through the AI controller's focus, so the controller must exist for "off" to mean anything.
		Scene.Dragon->SpawnDefaultController();
		Scene.Target->SetActorLocation(FRotator(0.f, TargetBearing, 0.f).Vector() * 1500.f);
		UAnimInstance* AnimInstance = Scene.Dragon->GetMesh()->GetAnimInstance();
		const float WindowStart = UBFBossAttackAbility::FindFirstHitWindowStart(*Attack.Montage);
		if (!Test.TestNotNull(TEXT("Dragon has an AI controller"), Scene.Dragon->GetController()) || !Test.TestNotNull(TEXT("Dragon has an anim instance"), AnimInstance)
			|| !Test.TestTrue(TEXT("The attack has a hit window"), WindowStart > 0.f) || !Test.TestTrue(TEXT("The attack starts"), Scene.Combat->StartAttack(Scene.Target, &Attack)))
		{
			return false;
		}
		OutSamples.Reset();
		for (int32 Frame = 0; Frame < 600 && IsAttackAbilityActive(*Scene.DragonASC); ++Frame)
		{
			Tick(World);
			const float Position = AnimInstance->Montage_GetPosition(Attack.Montage);
			if (Position >= WindowStart)
			{
				break;
			}
			OutSamples.Add({Position, static_cast<float>(Scene.Dragon->GetActorRotation().Yaw)});
		}
		return Test.TestTrue(TEXT("The wind-up was recorded"), OutSamples.Num() > 10);
	}
}

// Tracking off: the wind-up yaw comes from the clip alone, so it is the same wherever the target stands.
// Raw yaw cannot show this, because the clip's own root rotation still plays.
bool FBFBossAttackTrackingOffTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	const UBFBossAttackDefinition* Swipe = LoadObject<UBFBossAttackDefinition>(nullptr, TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_TailSwipeDouble.DA_Dragon_Attack_TailSwipeDouble"));
	const UBFBossAttackDefinition* ClawSwipe = LoadObject<UBFBossAttackDefinition>(nullptr, ClawSwipeAttackPath);
	if (!TestNotNull(TEXT("Double tail swipe loads"), Swipe) || !TestNotNull(TEXT("Claw swipe loads"), ClawSwipe))
	{
		return false;
	}
	TestEqual(TEXT("The double tail swipe does not track"), Swipe->TrackingRate, 0.f);
	TestTrue(FString::Printf(TEXT("The claw swipe still tracks (%.1f deg/s)"), ClawSwipe->TrackingRate), ClawSwipe->TrackingRate > 0.f);

	TArray<FYawSample> Behind;
	TArray<FYawSample> Aside;
	if (!RecordWindUpYaw(*this, *Swipe, 180.f, Behind) || !RecordWindUpYaw(*this, *Swipe, 150.f, Aside))
	{
		return false;
	}
	const int32 Count = FMath::Min(Behind.Num(), Aside.Num());
	float MaxPositionGap = 0.f;
	float MaxYawGap = 0.f;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		MaxPositionGap = FMath::Max(MaxPositionGap, FMath::Abs(Behind[Index].Position - Aside[Index].Position));
		MaxYawGap = FMath::Max(MaxYawGap, FMath::Abs(FMath::FindDeltaAngleDegrees(Behind[Index].Yaw, Aside[Index].Yaw)));
	}
	TestEqual(TEXT("Both runs reach the first hit window on the same frame"), Behind.Num(), Aside.Num());
	TestTrue(FString::Printf(TEXT("Both runs sample the same montage positions (max gap %.4f)"), MaxPositionGap), MaxPositionGap <= UE_KINDA_SMALL_NUMBER);
	TestTrue(FString::Printf(TEXT("A target 30 degrees apart does not change the wind-up yaw (max gap %.4f, end yaw %.2f)"), MaxYawGap, Behind.Last().Yaw), MaxYawGap <= Tolerance);
	return true;
}

namespace BFBossCombatTestData
{
	const TCHAR* TailSwipeDoubleAttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_TailSwipeDouble.DA_Dragon_Attack_TailSwipeDouble");
	// The left forepaw's swipe (spec 2026-12-18-dragon-left-claw-swipe), the right swipe's values mirrored.
	const TCHAR* LeftClawSwipeAttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_LeftClawSwipe.DA_Dragon_Attack_LeftClawSwipe");
	// The left forepaw's slam (spec 2026-12-18-dragon-left-claw-slam), the right slam's values mirrored.
	const TCHAR* LeftClawSlamAttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_LeftClawSlam.DA_Dragon_Attack_LeftClawSlam");
	// The right forepaw's slam, its shapes matched to the left slam's on 2026-12-18.
	const TCHAR* RightClawSlamAttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_RightClawSlam.DA_Dragon_Attack_RightClawSlam");

	// World points of every shape's ends (a sphere has one, a capsule two), on the current pose.
	void ShapePoints(const USkeletalMeshComponent& Mesh, const UBFBossAttackDefinition& Attack, TArray<FVector>& OutPoints)
	{
		OutPoints.Reset();
		for (const FBFBoneSweepShape& Shape : Attack.Shapes)
		{
			OutPoints.Add(Mesh.GetSocketTransform(Shape.Bone).TransformPosition(Shape.Offset));
			if (Shape.IsCapsule())
			{
				OutPoints.Add(Mesh.GetSocketTransform(Shape.EndBone).TransformPosition(Shape.EndOffset));
			}
		}
	}

	// Puts a floor under the dragon and lets it walk, as in PIE. SpawnScene leaves the dragon unpossessed with no floor, so its
	// movement mode stays None: the montage's root motion is extracted but never moves or turns the actor. That hid the double
	// tail swipe's second swing, which plays while the clip's root turns and travels 900 cm along the starting facing.
	bool StandOnFloor(FAutomationTestBase& Test, FBFTestWorld& World, FBossCombatScene& Scene)
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!Test.TestNotNull(TEXT("Floor mesh loads"), Cube))
		{
			return false;
		}
		// The cube is 100 cm a side. The floor is 600 m square, with its top at the bottom of the dragon's capsule.
		const float HalfHeight = Scene.Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Floor = World.Get()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),
			FTransform(FRotator::ZeroRotator, FVector(0.f, 0.f, -HalfHeight - 50.f), FVector(600.f, 600.f, 1.f)), Params);
		if (!Test.TestNotNull(TEXT("Floor spawns"), Floor))
		{
			return false;
		}
		// A static component refuses a new mesh after spawn.
		Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		UCharacterMovementComponent* Move = Scene.Dragon->GetCharacterMovement();
		Move->SetMovementMode(MOVE_Walking);
		Tick(World);
		return Test.TestEqual(TEXT("The dragon walks on the floor"), static_cast<int32>(Move->MovementMode.GetValue()), static_cast<int32>(MOVE_Walking));
	}

	// Plays the attack at 60 Hz with no target in reach and returns the middle of the fastest one-frame step inside the hit windows.
	bool FindFastestSegment(FAutomationTestBase& Test, const UBFBossAttackDefinition& Attack, FVector& OutPoint, float& OutSpeed, float& OutMontagePosition)
	{
		FBFTestWorld World;
		FBossCombatScene Scene;
		if (!SpawnScene(Test, World, Scene))
		{
			return false;
		}
		if (!StandOnFloor(Test, World, Scene))
		{
			return false;
		}
		Scene.Target->SetActorLocation(FVector(50000.f, 50000.f, 0.f));
		if (!Test.TestTrue(TEXT("The attack starts for the 60 Hz pass"), Scene.Combat->StartAttack(Scene.Target, &Attack)))
		{
			return false;
		}
		OutSpeed = 0.f;
		TArray<FVector> Previous;
		TArray<FVector> Current;
		bool bPreviousInWindow = false;
		for (int32 Frame = 0; Frame < 600 && IsAttackAbilityActive(*Scene.DragonASC); ++Frame)
		{
			Tick(World);
			ShapePoints(*Scene.Dragon->GetMesh(), Attack, Current);
			const bool bInWindow = Scene.DragonASC->HasMatchingGameplayTag(BFGameplayTags::State_HitWindow);
			if (bInWindow && bPreviousInWindow)
			{
				for (int32 Index = 0; Index < Current.Num(); ++Index)
				{
					const float Speed = FVector::Dist(Previous[Index], Current[Index]) / TickSeconds;
					if (Speed > OutSpeed)
					{
						OutSpeed = Speed;
						OutPoint = (Previous[Index] + Current[Index]) * 0.5f;
						OutMontagePosition = Scene.Dragon->GetMesh()->GetAnimInstance()->Montage_GetPosition(Attack.Montage) - TickSeconds * 0.5f;
					}
				}
			}
			Previous = Current;
			bPreviousInWindow = bInWindow;
		}
		return Test.TestTrue(TEXT("The hit window was seen at 60 Hz"), OutSpeed > 0.f);
	}

	void CheckHitAtThirtyFps(FAutomationTestBase& Test, const TCHAR* AttackPath)
	{
		const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
		if (!Test.TestNotNull(TEXT("Attack loads"), Attack))
		{
			return;
		}
		FVector FastestPoint = FVector::ZeroVector;
		float FastestSpeed = 0.f;
		float FastestPosition = -1.f;
		if (!FindFastestSegment(Test, *Attack, FastestPoint, FastestSpeed, FastestPosition))
		{
			return;
		}
		Test.AddInfo(FString::Printf(TEXT("%s fastest step %.0f cm/s at montage %.3f s, %s"), *Attack->GetName(), FastestSpeed, FastestPosition, *FastestPoint.ToString()));

		FBFTestWorld World;
		FBossCombatScene Scene;
		if (!SpawnScene(Test, World, Scene) || !StandOnFloor(Test, World, Scene))
		{
			return;
		}
		// The target stands at the middle of the fastest 1/60 s step of the real clip, so at 30 fps it falls between two sampled poses.
		Scene.Target->SetActorLocation(FastestPoint);
		if (!Test.TestTrue(TEXT("The attack starts for the 30 fps pass"), Scene.Combat->StartAttack(Scene.Target, Attack)))
		{
			return;
		}
		constexpr float ThirtyFps = 1.f / 30.f;
		// Each hit window damages once, so a target that another swing also reaches loses HP more than once. Every drop is kept, and
		// the one nearest the fastest step must be within two 30 fps frames of it.
		TArray<float> HitPositions;
		float LastHP = TargetHP;
		for (int32 Frame = 0; Frame < 300 && IsAttackAbilityActive(*Scene.DragonASC); ++Frame)
		{
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, ThirtyFps);
			const float HP = Scene.TargetASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
			if (HP < LastHP)
			{
				HitPositions.Add(Scene.Dragon->GetMesh()->GetAnimInstance()->Montage_GetPosition(Attack->Montage));
			}
			LastHP = HP;
		}
		float NearestGap = TNumericLimits<float>::Max();
		FString Hits;
		for (const float HitPosition : HitPositions)
		{
			NearestGap = FMath::Min(NearestGap, FMath::Abs(HitPosition - FastestPosition));
			Hits += FString::Printf(TEXT(" %.3f"), HitPosition);
		}
		Test.AddInfo(FString::Printf(TEXT("%s 30 fps hits at montage%s s (fastest step at %.3f s)"), *Attack->GetName(), *Hits, FastestPosition));
		Test.TestTrue(FString::Printf(TEXT("%s hits the target on its fastest segment at 30 fps (nearest hit %.3f s from the fastest step, %d hits)"), *Attack->GetName(), NearestGap, HitPositions.Num()),
			HitPositions.Num() > 0 && NearestGap <= 2.f * ThirtyFps);
	}
}

bool FBFBossAttackHitsAtThirtyFpsTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;
	CheckHitAtThirtyFps(*this, ClawSwipeAttackPath);
	CheckHitAtThirtyFps(*this, LeftClawSwipeAttackPath);
	CheckHitAtThirtyFps(*this, RightClawSlamAttackPath);
	CheckHitAtThirtyFps(*this, LeftClawSlamAttackPath);
	CheckHitAtThirtyFps(*this, TailSwipeDoubleAttackPath);
	return true;
}

namespace BFBossCombatTestData
{
	const TCHAR* PlayerClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");

	struct FSwordSwing
	{
		float DragonHPBefore = 0.f;
		float DragonHPAfter = 0.f;
		int32 DragonHits = 0;
		FName FirstBone;
	};

	// One light attack by the player at the origin facing +X, with the dragon's spine bone placed Distance cm ahead at the player's height.
	bool SwingAtDragon(FAutomationTestBase& Test, float Distance, FSwordSwing& Out)
	{
		FBFTestWorld World;
		FBossCombatScene Scene;
		if (!SpawnScene(Test, World, Scene))
		{
			return false;
		}
		Scene.Target->SetActorLocation(FVector(50000.f, 50000.f, 0.f));
		UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, PlayerClassPath);
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ABFPlayerCharacter* Player = PlayerClass ? World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform::Identity, Params) : nullptr;
		if (!Test.TestNotNull(TEXT("BP_PlayerCharacter spawns"), Player))
		{
			return false;
		}
		Player->GetCharacterMovement()->GravityScale = 0.f;
		Player->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Tick(World);

		// The dragon side-on, its spine bone straight ahead of the player.
		Scene.Dragon->SetActorRotation(FRotator(0.f, 90.f, 0.f));
		Tick(World);
		const FVector Spine = Scene.Dragon->GetMesh()->GetSocketLocation(TEXT("spine_02"));
		Scene.Dragon->AddActorWorldOffset(FVector(Distance, 0.f, Player->GetActorLocation().Z) - Spine);
		Tick(World);

		UBFAbilitySystemComponent* PlayerASC = Player->GetBFAbilitySystemComponent();
		FDelegateHandle HitHandle = PlayerASC->GenericGameplayEventCallbacks.FindOrAdd(BFGameplayTags::Event_Hit).AddLambda([&Out, Dragon = Scene.Dragon](const FGameplayEventData* Payload)
		{
			if (!Payload || Payload->Target.Get() != Dragon)
			{
				return;
			}
			++Out.DragonHits;
			const FHitResult* Hit = Payload->TargetData.Num() > 0 && Payload->TargetData.Get(0) ? Payload->TargetData.Get(0)->GetHitResult() : nullptr;
			if (Hit && Out.FirstBone.IsNone())
			{
				Out.FirstBone = Hit->BoneName;
			}
		});
		Out.DragonHPBefore = Scene.DragonASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
		PlayerASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
		PlayerASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Attack_Light);
		for (int32 Frame = 0; Frame < 120; ++Frame)
		{
			Tick(World);
		}
		Out.DragonHPAfter = Scene.DragonASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
		PlayerASC->GenericGameplayEventCallbacks.FindOrAdd(BFGameplayTags::Event_Hit).Remove(HitHandle);
		return true;
	}
}

bool FBFSwordHitsDragonTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;
	// The dragon's body radius is not known here, so the spine steps in from out of reach; the first landing is the sword just reaching the body's surface.
	for (float Distance = 600.f; Distance >= 100.f; Distance -= 50.f)
	{
		FSwordSwing Swing;
		if (!SwingAtDragon(*this, Distance, Swing))
		{
			return false;
		}
		if (Swing.DragonHits == 0)
		{
			continue;
		}
		AddInfo(FString::Printf(TEXT("Sword landed with the spine %.0f cm ahead: bone %s, HP %.0f -> %.0f"), Distance, *Swing.FirstBone.ToString(), Swing.DragonHPBefore, Swing.DragonHPAfter));
		TestEqual(TEXT("One swing hits the dragon once"), Swing.DragonHits, 1);
		TestTrue(TEXT("The swing lowers the dragon's HP"), Swing.DragonHPAfter < Swing.DragonHPBefore);
		TestFalse(TEXT("The hit result names the bone it struck"), Swing.FirstBone.IsNone());
		return true;
	}
	AddError(TEXT("The sword never reached the dragon between 600 and 100 cm"));
	return true;
}

bool FBFBossStartAIOnBeginPlayTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	if (!TestNotNull(TEXT("Dragon blueprint loads"), DragonClass))
	{
		return false;
	}
	TestTrue(TEXT("The dragon starts its AI on BeginPlay by default"), GetDefault<ABFBossCharacter>(DragonClass)->bStartAIOnBeginPlay);
	for (const bool bStartAI : { true, false })
	{
		FBFTestWorld World;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.CustomPreSpawnInitialization = [bStartAI](AActor* Actor) { PrepareDragonAI(*Actor, bStartAI); };
		ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
		UStateTreeAIComponent* Tree = Dragon ? Dragon->GetStateTreeAI() : nullptr;
		if (!TestNotNull(TEXT("Dragon spawns with a boss AI controller"), Tree))
		{
			return false;
		}
		Dragon->GetCharacterMovement()->GravityScale = 0.f;
		Tick(World);
		TestEqual(FString::Printf(TEXT("The StateTree runs after BeginPlay only when the flag is on (flag %d)"), bStartAI ? 1 : 0), Tree->IsRunning(), bStartAI);
		if (!bStartAI)
		{
			// Same call as bf.Cheat.BossAI on.
			Tree->StartLogic();
			TestTrue(TEXT("StartLogic starts the tree left stopped by the flag"), Tree->IsRunning());
		}
		Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFBossDeadStateTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	if (!TestNotNull(TEXT("Dragon blueprint loads"), DragonClass))
	{
		return false;
	}
	const auto IsActive = [](const UStateTreeAIComponent& Tree, FName State) { return Tree.GetActiveStateNames().Contains(State); };
	for (const bool bStartAI : { true, false })
	{
		FBFTestWorld World;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.CustomPreSpawnInitialization = [bStartAI](AActor* Actor) { PrepareDragonAI(*Actor, bStartAI); };
		ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
		UStateTreeAIComponent* Tree = Dragon ? Dragon->GetStateTreeAI() : nullptr;
		if (!TestNotNull(TEXT("Dragon spawns with a boss AI controller"), Tree))
		{
			return false;
		}
		Dragon->GetCharacterMovement()->GravityScale = 0.f;
		Tick(World);
		if (bStartAI)
		{
			Tick(World);
			TestTrue(TEXT("A living dragon's tree starts in Dormant"), IsActive(*Tree, TEXT("Dormant")));
			ApplyLethalDamage(*Dragon->GetAbilitySystemComponent());
			Tick(World);
			TestTrue(TEXT("Event.Death takes the running tree to Dead"), IsActive(*Tree, TEXT("Dead")));
			TestFalse(TEXT("Dormant is left on death"), IsActive(*Tree, TEXT("Dormant")));
		}
		else
		{
			// bStartAIOnBeginPlay is off: the dragon dies before bf.Cheat.BossAI on starts its tree.
			ApplyLethalDamage(*Dragon->GetAbilitySystemComponent());
			Tick(World);
			Tree->StartLogic();
			Tick(World);
			TestTrue(TEXT("A tree started after death enters Dead"), IsActive(*Tree, TEXT("Dead")));
			TestFalse(TEXT("A tree started after death does not enter Dormant"), IsActive(*Tree, TEXT("Dormant")));
		}
		TestTrue(TEXT("The dead dragon carries State.Dead"), Dragon->GetAbilitySystemComponent()->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
		Tree->StopLogic(TEXT("Test end"));
	}
	return true;
}

bool FBFBossTurnTargetLockTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	// The target starts 100 degrees to the right and moves to 100 degrees left while the right turn plays.
	// The turn keeps the facing chosen when it started, and the next turn request is chosen from where the target is then.
	constexpr float StartSide = 100.f;
	constexpr float TargetDistance = 1500.f;
	const auto PointAt = [](float Yaw) { return FRotator(0.f, Yaw, 0.f).Vector() * TargetDistance; };
	for (const float MoveAt : { 0.8f, 2.0f })
	{
		FBFTestWorld World;
		FBossCombatScene Scene;
		if (!SpawnScene(*this, World, Scene) || !StandOnFloor(*this, World, Scene))
		{
			return false;
		}
		const UBFBossLocomotionSettings* Settings = Scene.Locomotion->GetSettings();
		UAnimInstance* AnimInstance = Scene.Dragon->GetMesh()->GetAnimInstance();
		if (!TestNotNull(TEXT("Locomotion settings load"), Settings) || !TestNotNull(TEXT("Turn right montage is set"), Settings ? Settings->TurnRightMontage.Get() : nullptr))
		{
			return false;
		}
		const float StartYaw = Scene.Dragon->GetActorRotation().Yaw;
		Scene.Target->SetActorLocation(Scene.Dragon->GetActorLocation() + PointAt(StartYaw + StartSide));
		TestTrue(TEXT("The dragon starts a turn toward the target"), Scene.Locomotion->TurnToward(Scene.Target) == EBFBossMoveResult::Turning);
		TestTrue(TEXT("The turn is the right turn"), AnimInstance->Montage_IsPlaying(Settings->TurnRightMontage));

		float Turned = 0.f;
		float LastYaw = StartYaw;
		float MaxRate = 0.f;
		bool bMoved = false;
		float Elapsed = 0.f;
		for (int32 Frame = 0; Frame < 600 && AnimInstance->Montage_IsPlaying(Settings->TurnRightMontage); ++Frame)
		{
			if (!bMoved && Elapsed >= MoveAt)
			{
				Scene.Target->SetActorLocation(Scene.Dragon->GetActorLocation() + PointAt(StartYaw - StartSide));
				bMoved = true;
			}
			Tick(World);
			Elapsed += TickSeconds;
			const float Yaw = Scene.Dragon->GetActorRotation().Yaw;
			const float Step = FRotator::NormalizeAxis(Yaw - LastYaw);
			Turned += Step;
			MaxRate = FMath::Max(MaxRate, FMath::Abs(Step) / TickSeconds);
			LastYaw = Yaw;
		}
		AddInfo(FString::Printf(TEXT("Target moved at %.1f s: one turn montage turned %.2f degrees in %.2f s, top rate %.1f deg/s"), MoveAt, Turned, Elapsed, MaxRate));
		TestTrue(FString::Printf(TEXT("The target moved during the turn (at %.1f s)"), MoveAt), bMoved);
		TestFalse(TEXT("The turn montage ends"), AnimInstance->Montage_IsPlaying(Settings->TurnRightMontage));
		TestTrue(FString::Printf(TEXT("One turn turns no more than the angle chosen at its start (%.2f of %.0f degrees)"), Turned, StartSide), Turned <= StartSide + 1.f && Turned >= 0.f);
		TestEqual(TEXT("The turn ends on the facing chosen at its start"), static_cast<float>(FRotator::NormalizeAxis(Scene.Dragon->GetActorRotation().Yaw - (StartYaw + StartSide))), 0.f, 1.f);

		// The next turn is chosen anew from where the target is now, the short way round.
		const float YawToMovedTarget = Scene.Locomotion->GetSignedYawTo(Scene.Target);
		TestTrue(TEXT("A new turn request turns toward the moved target"), Scene.Locomotion->TurnToward(Scene.Target) == EBFBossMoveResult::Turning);
		TestTrue(FString::Printf(TEXT("The new turn goes the short way to the moved target (%.2f degrees)"), YawToMovedTarget),
			AnimInstance->Montage_IsPlaying(YawToMovedTarget > 0.f ? Settings->TurnRightMontage : Settings->TurnLeftMontage));
	}
	return true;
}

bool FBFBossTurnClipByAngleTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	// A turn up to TurnSmallMaxAngle plays the small (45-degree) clip of its side, a larger one the 90-degree clip.
	// Either way the warp ends the turn on the target. The angles come from the locomotion asset, so retuning keeps the test valid.
	constexpr float TargetDistance = 1500.f;
	for (const bool bSmall : { true, false })
	{
		for (const float Side : { 1.f, -1.f })
		{
			FBFTestWorld World;
			FBossCombatScene Scene;
			if (!SpawnScene(*this, World, Scene) || !StandOnFloor(*this, World, Scene))
			{
				return false;
			}
			const UBFBossLocomotionSettings* Settings = Scene.Locomotion->GetSettings();
			if (!TestNotNull(TEXT("Locomotion settings load"), Settings))
			{
				return false;
			}
			const bool bRight = Side > 0.f;
			const UAnimMontage* Expected = bSmall ? (bRight ? Settings->TurnSmallRightMontage.Get() : Settings->TurnSmallLeftMontage.Get())
				: (bRight ? Settings->TurnRightMontage.Get() : Settings->TurnLeftMontage.Get());
			if (!TestNotNull(TEXT("The expected turn montage is set"), Expected))
			{
				return false;
			}
			const float Angle = bSmall ? 0.5f * (Settings->TurnStartAngle + Settings->TurnSmallMaxAngle) : FMath::Min(Settings->TurnSmallMaxAngle + 30.f, 170.f);
			const float StartYaw = Scene.Dragon->GetActorRotation().Yaw;
			Scene.Target->SetActorLocation(Scene.Dragon->GetActorLocation() + FRotator(0.f, StartYaw + Side * Angle, 0.f).Vector() * TargetDistance);
			TestTrue(TEXT("The dragon starts a turn toward the target"), Scene.Locomotion->TurnToward(Scene.Target) == EBFBossMoveResult::Turning);
			UAnimInstance* AnimInstance = Scene.Dragon->GetMesh()->GetAnimInstance();
			TestTrue(FString::Printf(TEXT("A %.1f-degree turn plays %s"), Side * Angle, *GetNameSafe(Expected)), AnimInstance->Montage_IsPlaying(Expected));
			for (int32 Frame = 0; Frame < 600 && AnimInstance->Montage_IsPlaying(Expected); ++Frame)
			{
				Tick(World);
			}
			TestFalse(TEXT("The turn montage ends"), AnimInstance->Montage_IsPlaying(Expected));
			const float EndError = FRotator::NormalizeAxis(Scene.Dragon->GetActorRotation().Yaw - (StartYaw + Side * Angle));
			AddInfo(FString::Printf(TEXT("%s, %.1f degrees: end error %.2f degrees"), *GetNameSafe(Expected), Side * Angle, EndError));
			TestEqual(TEXT("The turn ends facing the target"), EndError, 0.f, 1.f);
		}
	}
	return true;
}

bool FBFBossWindowHitAttackRulesTest::RunTest(const FString& Parameters)
{
	UBFBossAttackDefinition* Attack = NewObject<UBFBossAttackDefinition>();
	const UBFAttackDefinition* Shared = NewObject<UBFAttackDefinition>();
	const UBFAttackDefinition* Second = NewObject<UBFAttackDefinition>();
	Attack->HitAttack = Shared;
	TestTrue(TEXT("Without window entries every window uses HitAttack"), Attack->GetHitAttackForWindow(0) == Shared && Attack->GetHitAttackForWindow(1) == Shared);
	Attack->WindowHitAttacks = { nullptr, Second };
	TestTrue(TEXT("An empty entry uses HitAttack"), Attack->GetHitAttackForWindow(0) == Shared);
	TestTrue(TEXT("A window entry replaces HitAttack for that window"), Attack->GetHitAttackForWindow(1) == Second);
	TestTrue(TEXT("A window past the entries uses HitAttack"), Attack->GetHitAttackForWindow(2) == Shared);
	TestTrue(TEXT("A negative window index uses HitAttack"), Attack->GetHitAttackForWindow(INDEX_NONE) == Shared);
	return true;
}

bool FBFBossDamagePerWindowTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	FBFTestWorld World;
	FBossCombatScene Scene;
	const UBFBossAttackDefinition* Swipe = LoadObject<UBFBossAttackDefinition>(nullptr, SwipeAttackPath);
	if (!TestNotNull(TEXT("Double tail swipe attack loads"), Swipe) || !SpawnScene(*this, World, Scene))
	{
		return false;
	}
	UBFHitSweepComponent* HitSweep = Scene.Dragon->FindComponentByClass<UBFHitSweepComponent>();
	const UBFAttackDefinition* First = Swipe->GetHitAttackForWindow(0);
	const UBFAttackDefinition* Second = Swipe->GetHitAttackForWindow(1);
	if (!TestNotNull(TEXT("Dragon has a hit sweep component"), HitSweep) || !TestNotNull(TEXT("The first swing has a hit attack"), First)
		|| !TestNotNull(TEXT("The second swing has a hit attack"), Second))
	{
		return false;
	}
	TestTrue(TEXT("The two swings use different hit attacks"), First != Second);
	Tick(World);
	if (!TestTrue(TEXT("The double tail swipe starts"), Scene.Combat->StartAttack(Scene.Target, Swipe)))
	{
		return false;
	}

	// The windows are opened by hand, as in HitsOncePerWindow, so the test does not depend on where the tail passes.
	const UAnimMontage* Montage = Swipe->Montage;
	const auto HP = [&Scene]() { return Scene.TargetASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()); };
	HitSweep->BeginHitWindow(Montage, 1.f, 1.5f);
	SendHit(*Scene.Dragon, *Scene.Target);
	HitSweep->EndHitWindow(Montage, 1.f);
	const float FirstDamage = TargetHP - HP();
	HitSweep->BeginHitWindow(Montage, 2.f, 2.5f);
	SendHit(*Scene.Dragon, *Scene.Target);
	HitSweep->EndHitWindow(Montage, 2.f);
	const float SecondDamage = TargetHP - FirstDamage - HP();
	AddInfo(FString::Printf(TEXT("Double tail swipe damage %.2f then %.2f (multipliers %.4f and %.4f)"), FirstDamage, SecondDamage, First->AttackMultiplier, Second->AttackMultiplier));
	TestTrue(TEXT("The first swing damages the target"), FirstDamage > Tolerance);
	// Damage scales with the multiplier, so the two swings keep the ratio of their hit attacks.
	TestEqual(TEXT("The second swing deals its own hit attack's damage"), SecondDamage, FirstDamage * Second->AttackMultiplier / First->AttackMultiplier, 0.05f);
	Scene.DragonASC->CancelAllAbilities();
	return true;
}

#endif
