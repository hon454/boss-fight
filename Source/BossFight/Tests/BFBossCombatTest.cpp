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
#include "Components/CapsuleComponent.h"
#include "Abilities/GameplayAbilityTargetTypes.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFBoneSweepShape.h"
#include "Combat/BFHitSweepComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "Tests/BFTestBossAttacks.h"
#include "Tests/BFTestCues.h"
#include "Tests/BFTestDummies.h"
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
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFSwordMissTest, "BossFight.Dragon.SwordMissIsSilent",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossOutOfHPTest, "BossFight.Dragon.OutOfHP",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossTurnClipByAngleTest, "BossFight.Dragon.Turn.ClipByAngle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossDamagePerWindowTest, "BossFight.Dragon.Attack.DamagePerWindow",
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

namespace BFBossCombatTestData
{
	// Plays Attack at a target too far around to reach, with a hitstop before the lock. The boss turns by the whole tracking rate times the time
	// to the lock, however its curve shares the turn out and whether or not the optional link leaves a part of the curve out, and never farther.
	void CheckTrackAndLock(FAutomationTestBase& Test, const UBFBossAttackDefinition& Asset, bool bTakeLink)
	{
		const FString Name = Asset.GetName() + (Asset.HasOptionalLink() ? (bTakeLink ? TEXT(" with its link") : TEXT(" without its link")) : TEXT(""));
		UBFBossAttackDefinition* Attack = DuplicateObject<UBFBossAttackDefinition>(&Asset, GetTransientPackage());
		Attack->OptionalLinkChance = bTakeLink ? 1.f : 0.f;
		FBFTestWorld World;
		FBossCombatScene Scene;
		if (!SpawnScene(Test, World, Scene))
		{
			return;
		}
		// Tracking turns through the AI controller's focus; a spawned actor in a test world has none yet.
		Scene.Dragon->SpawnDefaultController();
		UAnimInstance* AnimInstance = Scene.Dragon->GetMesh()->GetAnimInstance();
		if (!Test.TestNotNull(TEXT("Dragon has an AI controller"), Scene.Dragon->GetController()) || !Test.TestNotNull(TEXT("Dragon has an anim instance"), AnimInstance))
		{
			return;
		}
		const UAnimMontage* Montage = Attack->Montage;
		const float LockAt = BFBossLocomotionRules::FacingLockTime(UBFBossAttackAbility::FindFirstAttackStart(*Montage), Attack->FacingLockLead);
		// Far enough past the reach that the turn never slows down for its aim.
		constexpr float OutOfReach = 60.f;
		constexpr float MaxBearing = 175.f;
		const float Reach = Attack->TrackingRate * LockAt;
		const float Bearing = FMath::Min(Reach + OutOfReach, MaxBearing);
		if (!Test.TestTrue(FString::Printf(TEXT("%s: a target at %.0f degrees is out of its reach of %.0f"), *Name, Bearing, Reach), Bearing > Reach))
		{
			return;
		}
		Scene.Target->SetActorLocation(FRotator(0.f, Bearing, 0.f).Vector() * 3000.f);
		const float StartYaw = Scene.Dragon->GetActorRotation().Yaw;
		if (!Test.TestTrue(Name + TEXT(" starts"), Scene.Combat->StartAttack(Scene.Target, Attack)))
		{
			return;
		}

		// The same hitstop the verification measured: dilation 0.05 for 0.05 s, at montage 0.8 s, before the lock.
		constexpr float HitStopAt = 0.8f;
		constexpr int32 HitStopFrames = 3;
		int32 HitStopFramesLeft = -1;
		float LockedPosition = -1.f;
		float LockedYaw = 0.f;
		// The yaw at which the dragon must stand still for the rest of the attack.
		const bool bTurnsAfterLock = Attack->HitTrackingRate > 0.f;
		const float StillFrom = bTurnsAfterLock ? Attack->HitTrackingEnd : LockAt;
		TOptional<float> StillYaw;
		float MaxYawChangeWhenStill = 0.f;
		// The dragon's own clock (world time times its dilation) up to the lock, for the tracking speed.
		float DragonSecondsToLock = 0.f;
		float FastestTurn = 0.f;
		FString YawRecord;
		for (int32 Frame = 0; Frame < 1200 && IsAttackAbilityActive(*Scene.DragonASC); ++Frame)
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
			const float YawBefore = Scene.Dragon->GetActorRotation().Yaw;
			Tick(World);
			const float Yaw = Scene.Dragon->GetActorRotation().Yaw;
			const float NewPosition = AnimInstance->Montage_GetPosition(Montage);
			YawRecord += FString::Printf(TEXT("%d:%.2f@%.3f "), Frame, Yaw, NewPosition);
			if (LockedPosition < 0.f)
			{
				DragonSecondsToLock += TickSeconds * Dilation;
				FastestTurn = FMath::Max(FastestTurn, FMath::Abs(FMath::FindDeltaAngleDegrees(YawBefore, Yaw)) / (TickSeconds * Dilation));
				if (Scene.Locomotion->IsFacingLocked())
				{
					LockedPosition = NewPosition;
					LockedYaw = Yaw;
					if (!bTurnsAfterLock)
					{
						StillYaw = LockedYaw;
					}
				}
			}
			// With a turn after the lock, the frame that passes its end may still turn.
			if (Scene.Locomotion->IsFacingLocked() && Position >= StillFrom)
			{
				StillYaw = StillYaw.Get(Yaw);
				MaxYawChangeWhenStill = FMath::Max(MaxYawChangeWhenStill, FMath::Abs(FMath::FindDeltaAngleDegrees(StillYaw.GetValue(), Yaw)));
			}
		}

		Test.TestTrue(Name + TEXT(": the hitstop happened before the lock"), HitStopFramesLeft >= 0);
		Test.TestTrue(Name + TEXT(": the facing locked"), LockedPosition >= 0.f);
		// One frame of montage time is the step between two checks.
		Test.TestTrue(FString::Printf(TEXT("%s: the lock waits for the montage lock position %.3f despite the hitstop (locked at %.4f)"), *Name, LockAt, LockedPosition),
			LockedPosition >= LockAt - UE_KINDA_SMALL_NUMBER && LockedPosition <= LockAt + 2.f * TickSeconds * Attack->PlayRate);
		const float Turned = FRotator::ClampAxis(LockedYaw - StartYaw);
		const float Most = Attack->TrackingRate * DragonSecondsToLock;
		Test.TestTrue(FString::Printf(TEXT("%s turns by its whole rate and no farther (%.2f of %.2f degrees in %.3f s)"), *Name, Turned, Most, DragonSecondsToLock), Turned <= Most + 0.1f && Turned >= Most * 0.95f);
		Test.TestTrue(FString::Printf(TEXT("%s: the turn gathers, faster than its rate of %.0f degrees a second at its fastest (%.1f)"), *Name, Attack->TrackingRate, FastestTurn), FastestTurn > Attack->TrackingRate * 1.05f);
		Test.AddInfo(Name + TEXT(" yaw per frame (frame:yaw@montage) ") + YawRecord);
		Test.TestTrue(FString::Printf(TEXT("%s: the yaw does not change from montage %.2f s on (max %.4f)"), *Name, StillFrom, MaxYawChangeWhenStill), StillYaw.IsSet() && MaxYawChangeWhenStill <= Tolerance);
	}
}

bool FBFBossAttackTrackAndLockTest::RunTest(const FString& Parameters)
{
	int32 Checked = 0;
	for (const UBFBossAttackDefinition* Attack : BFTestBossAttacks::LoadDragonAttacks(*this))
	{
		if (Attack->TrackingCurve.GetRichCurveConst()->IsEmpty())
		{
			continue;
		}
		++Checked;
		BFBossCombatTestData::CheckTrackAndLock(*this, *Attack, false);
		if (Attack->HasOptionalLink())
		{
			BFBossCombatTestData::CheckTrackAndLock(*this, *Attack, true);
		}
	}
	TestTrue(TEXT("Some attacks share their turn out by a curve"), Checked > 0);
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

	const UBFBossAttackDefinition* ClawSwipe = LoadObject<UBFBossAttackDefinition>(nullptr, ClawSwipeAttackPath);
	if (!TestNotNull(TEXT("Claw swipe loads"), ClawSwipe))
	{
		return false;
	}
	TestTrue(FString::Printf(TEXT("The claw swipe still tracks (%.1f deg/s)"), ClawSwipe->TrackingRate), ClawSwipe->TrackingRate > 0.f);

	const UBFBossAttackDefinition* Tail = LoadObject<UBFBossAttackDefinition>(nullptr, SwipeAttackPath);
	TArray<FYawSample> First;
	TArray<FYawSample> Second;
	if (!TestNotNull(TEXT("Double tail swipe loads"), Tail) || !RecordWindUpYaw(*this, *Tail, 180.f, First) || !RecordWindUpYaw(*this, *Tail, 150.f, Second))
	{
		return false;
	}
	TestEqual(TEXT("The tail swipe does not track"), Tail->TrackingRate, 0.f);
	TestEqual(TEXT("The tail swipe does not track in its hit windows"), Tail->HitTrackingRate, 0.f);
	const int32 Count = FMath::Min(First.Num(), Second.Num());
	float MaxPositionGap = 0.f;
	float MaxYawGap = 0.f;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		MaxPositionGap = FMath::Max(MaxPositionGap, FMath::Abs(First[Index].Position - Second[Index].Position));
		MaxYawGap = FMath::Max(MaxYawGap, FMath::Abs(FMath::FindDeltaAngleDegrees(First[Index].Yaw, Second[Index].Yaw)));
	}
	TestEqual(TEXT("Both runs reach the first hit window on the same frame"), First.Num(), Second.Num());
	TestTrue(FString::Printf(TEXT("Both runs sample the same montage positions (max gap %.4f)"), MaxPositionGap), MaxPositionGap <= UE_KINDA_SMALL_NUMBER);
	TestTrue(FString::Printf(TEXT("A target 30 degrees apart does not change the wind-up yaw (max gap %.4f, end yaw %.2f)"), MaxYawGap, First.Last().Yaw), MaxYawGap <= Tolerance);
	return true;
}

namespace BFBossCombatTestData
{
	// Puts a floor under the dragon and lets it walk, as in PIE. SpawnScene leaves the dragon unpossessed with no floor, so its
	// movement mode stays None: the montage's root motion is extracted but never moves or turns the actor. That hid the double
	// tail swipe's second swing, which plays while the clip's root turns and travels 900 cm along the starting facing.
	bool StandOnFloor(FAutomationTestBase& Test, FBFTestWorld& World, FBossCombatScene& Scene)
	{
		if (!World.StandOnFloor(*Scene.Dragon))
		{
			Test.AddError(TEXT("The floor does not spawn"));
			return false;
		}
		Tick(World);
		return Test.TestEqual(TEXT("The dragon walks on the floor"), static_cast<int32>(Scene.Dragon->GetCharacterMovement()->MovementMode.GetValue()), static_cast<int32>(MOVE_Walking));
	}

	// The shapes one hit window sweeps. Read from the asset here, not through BFBoneSweepRules::SelectWindowShapes, so that a wrong choice there shows.
	const TArray<FBFBoneSweepShape>& ReadWindowShapes(const UBFBossAttackDefinition& Attack, int32 Window)
	{
		return Attack.WindowShapes.IsValidIndex(Window) && !Attack.WindowShapes[Window].Shapes.IsEmpty() ? Attack.WindowShapes[Window].Shapes : Attack.Shapes;
	}

	// World points of every shape's ends (a sphere has one, a capsule two), on the current pose.
	void ShapePoints(const USkeletalMeshComponent& Mesh, TConstArrayView<FBFBoneSweepShape> Shapes, TArray<FVector>& OutPoints)
	{
		OutPoints.Reset();
		for (const FBFBoneSweepShape& Shape : Shapes)
		{
			OutPoints.Add(Mesh.GetSocketTransform(Shape.Bone).TransformPosition(Shape.Offset));
			if (Shape.IsCapsule())
			{
				OutPoints.Add(Mesh.GetSocketTransform(Shape.EndBone).TransformPosition(Shape.EndOffset));
			}
		}
	}

	struct FSweptWindow
	{
		// The middle of the fastest one-frame step of the window's shapes.
		FVector FastestPoint = FVector::ZeroVector;
		float FastestSpeed = 0.f;
		float FastestPosition = -1.f;
		// Where the montage was when this window hit the dummy that stands for it.
		TArray<float> HitPositions;
	};

	struct FSweptAttack
	{
		TArray<FSweptWindow> Windows;
		float LockedYaw = 0.f;
		bool bLocked = false;
	};

	// Plays the attack once on a floor. The dragon tracks a target far straight ahead, so every play locks the same facing. A dummy stands
	// on each of Spots, one for each hit window, and only that window's hits on it count.
	bool PlaySweeps(FAutomationTestBase& Test, const UBFBossAttackDefinition& Attack, float FrameSeconds, TConstArrayView<FVector> Spots, FSweptAttack& Out)
	{
		FBFTestWorld World;
		FBossCombatScene Scene;
		if (!SpawnScene(Test, World, Scene) || !StandOnFloor(Test, World, Scene))
		{
			return false;
		}
		// Tracking turns through the AI controller's focus.
		Scene.Dragon->SpawnDefaultController();
		Scene.Target->SetActorLocation(FVector(50000.f, 0.f, 0.f));
		const UBFHitSweepComponent* HitSweep = Scene.Dragon->FindComponentByClass<UBFHitSweepComponent>();
		if (!Test.TestNotNull(TEXT("Dragon has an AI controller"), Scene.Dragon->GetController()) || !Test.TestNotNull(TEXT("Dragon has a hit sweep component"), HitSweep))
		{
			return false;
		}
		TBFTestDummies<> Dummies;
		for (const FVector& Spot : Spots)
		{
			Dummies.Add(World, Spot);
		}
		const int32 BaseSerial = HitSweep->GetHitWindowSerial();
		if (!Test.TestTrue(FString::Printf(TEXT("%s starts"), *Attack.GetName()), Scene.Combat->StartAttack(Scene.Target, &Attack)))
		{
			return false;
		}

		constexpr float MaxSeconds = 20.f;
		const USkeletalMeshComponent& Mesh = *Scene.Dragon->GetMesh();
		TArray<FVector> Previous;
		TArray<FVector> Current;
		int32 PreviousWindow = INDEX_NONE;
		for (float Seconds = 0.f; Seconds < MaxSeconds && IsAttackAbilityActive(*Scene.DragonASC); Seconds += FrameSeconds)
		{
			Dummies.HoldPlaces();
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, FrameSeconds);
			const float Position = Mesh.GetAnimInstance()->Montage_GetPosition(Attack.Montage);
			if (!Out.bLocked && Scene.Locomotion->IsFacingLocked())
			{
				Out.bLocked = true;
				Out.LockedYaw = Scene.Dragon->GetActorRotation().Yaw;
			}
			// The last window the frame opened. No two windows of an attack are so close that one frame holds both.
			const int32 OpenedWindow = HitSweep->GetHitWindowSerial() - BaseSerial - 1;
			Dummies.ReadHits([&Out, OpenedWindow, Position](int32 Index)
			{
				if (Index == OpenedWindow)
				{
					Out.Windows[Index].HitPositions.Add(Position);
				}
			});

			const int32 Window = HitSweep->IsHitWindowActive() ? OpenedWindow : INDEX_NONE;
			if (Out.Windows.IsValidIndex(Window))
			{
				ShapePoints(Mesh, ReadWindowShapes(Attack, Window), Current);
				FSweptWindow& Swept = Out.Windows[Window];
				for (int32 Index = 0; Window == PreviousWindow && Index < Current.Num(); ++Index)
				{
					const float Speed = FVector::Dist(Previous[Index], Current[Index]) / FrameSeconds;
					if (Speed > Swept.FastestSpeed)
					{
						Swept.FastestSpeed = Speed;
						Swept.FastestPoint = (Previous[Index] + Current[Index]) * 0.5f;
						Swept.FastestPosition = Position - FrameSeconds * 0.5f;
					}
				}
				Previous = Current;
			}
			PreviousWindow = Window;
		}
		return true;
	}

	// For each hit window, a target stands in the middle of the fastest 1/60 s step of the real clip, so at 30 fps it falls between two sampled poses.
	void CheckHitsAtThirtyFps(FAutomationTestBase& Test, const UBFBossAttackDefinition& Asset)
	{
		constexpr float ThirtyFps = 1.f / 30.f;
		const FString Name = Asset.GetName();
		const int32 WindowCount = BFTestBossAttacks::CountHitWindows(*Asset.Montage);
		const UBFBossAttackDefinition* Attack = &Asset;
		if (Asset.HasOptionalLink())
		{
			// Both plays must go the same way through the montage.
			UBFBossAttackDefinition* Fixed = DuplicateObject<UBFBossAttackDefinition>(&Asset, GetTransientPackage());
			Fixed->OptionalLinkChance = 1.f;
			Attack = Fixed;
		}
		FSweptAttack Search;
		Search.Windows.SetNum(WindowCount);
		if (!PlaySweeps(Test, *Attack, TickSeconds, {}, Search))
		{
			return;
		}
		TArray<FVector> Spots;
		for (int32 Window = 0; Window < WindowCount; ++Window)
		{
			if (!Test.TestTrue(FString::Printf(TEXT("%s window %d moves its shapes at 60 Hz"), *Name, Window + 1), Search.Windows[Window].FastestSpeed > 0.f))
			{
				return;
			}
			Spots.Add(Search.Windows[Window].FastestPoint);
		}
		FSweptAttack Check;
		Check.Windows.SetNum(WindowCount);
		if (!PlaySweeps(Test, *Attack, ThirtyFps, Spots, Check))
		{
			return;
		}
		Test.TestTrue(FString::Printf(TEXT("%s locks its facing in both plays"), *Name), Search.bLocked && Check.bLocked);
		if (Attack->TrackingRate > 0.f)
		{
			// Without tracking only the clip turns the dragon, and the frame that locks reads a fast turn at another moment.
			Test.TestEqual(FString::Printf(TEXT("%s locks the same facing in both plays"), *Name), Check.LockedYaw, Search.LockedYaw, 1.f);
		}
		for (int32 Window = 0; Window < WindowCount; ++Window)
		{
			const FSweptWindow& Fastest = Search.Windows[Window];
			float NearestGap = TNumericLimits<float>::Max();
			for (const float HitPosition : Check.Windows[Window].HitPositions)
			{
				NearestGap = FMath::Min(NearestGap, FMath::Abs(HitPosition - Fastest.FastestPosition));
			}
			const FString What = FString::Printf(TEXT("%s window %d hits the target on its fastest step at 30 fps (%.0f cm/s at montage %.3f s, %s; %d hits, nearest %.3f s away; locked yaw %.2f and %.2f)"), *Name, Window + 1,
				Fastest.FastestSpeed, Fastest.FastestPosition, *Fastest.FastestPoint.ToCompactString(), Check.Windows[Window].HitPositions.Num(), NearestGap, Search.LockedYaw, Check.LockedYaw);
			Test.AddInfo(What);
			// Within two 30 fps frames.
			Test.TestTrue(What, NearestGap <= 2.f * ThirtyFps);
		}
	}
}

bool FBFBossAttackHitsAtThirtyFpsTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	const FName Checked[] = { TEXT("DA_Dragon_Attack_RightClawSwipe"), TEXT("DA_Dragon_Attack_LeftClawSwipe"), TEXT("DA_Dragon_Attack_RightClawSlam"), TEXT("DA_Dragon_Attack_LeftClawSlam"),
		TEXT("DA_Dragon_Attack_RightClawAndBiteCombo"), TEXT("DA_Dragon_Attack_TailSwipeDouble"), TEXT("DA_Dragon_Attack_TurnLeftClawSwipe"), TEXT("DA_Dragon_Attack_TurnRightClawSwipe"),
		TEXT("DA_Dragon_Attack_RearingFireballs"), TEXT("DA_Dragon_Attack_RushCombo") };
	const TMap<FName, FString> Excluded = {
		{ TEXT("DA_Dragon_Attack_Roar"), TEXT("Its sphere stands still, so no frame rate steps over a target.") },
		{ TEXT("DA_Dragon_Attack_DiveSlam"), TEXT("Its way depends on where the target stands. BossFight.Dragon.DiveSlam.HitsOnceWhereTheTargetStood hits it at 30 fps.") } };
	for (const UBFBossAttackDefinition* Attack : BFTestBossAttacks::LoadDragonAttacks(*this))
	{
		if (BFTestBossAttacks::CountHitWindows(*Attack->Montage) == 0)
		{
			continue;
		}
		const bool bChecked = MakeArrayView(Checked).Contains(Attack->GetFName());
		// Add a new sweeping attack to Checked. Excluded is only for one that this check cannot measure, with the reason.
		TestTrue(FString::Printf(TEXT("%s sweeps, so it is either checked or excluded with a reason"), *Attack->GetName()), bChecked != Excluded.Contains(Attack->GetFName()));
		if (bChecked)
		{
			CheckHitsAtThirtyFps(*this, *Attack);
		}
	}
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
		uint64 HitFrame = 0;
		FHitResult FirstHit;
		TArray<BFTestCues::FRecorder::FCue> SlashCues;
	};

	// Well inside the sword's reach, which ends 300 cm from the spine bone.
	constexpr float SpineDistance = 250.f;

	// One light attack by the player at the origin facing +X, with the dragon's spine bone straight ahead at the player's height.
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
			if (Hit && Out.DragonHits == 1)
			{
				Out.FirstHit = *Hit;
				Out.HitFrame = GFrameCounter;
			}
		});
		const BFTestCues::FRecorder Cues(*Scene.Dragon);
		Out.DragonHPBefore = Scene.DragonASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
		PlayerASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Attack_Light);
		PlayerASC->AbilityInputTagReleased(BFGameplayTags::InputTag_Attack_Light);
		for (int32 Frame = 0; Frame < 120; ++Frame)
		{
			Tick(World);
		}
		Out.DragonHPAfter = Scene.DragonASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
		Out.SlashCues = Cues.Find(BFGameplayTags::GameplayCue_Hit_Slash);
		PlayerASC->GenericGameplayEventCallbacks.FindOrAdd(BFGameplayTags::Event_Hit).Remove(HitHandle);
		return true;
	}
}

bool FBFSwordHitsDragonTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	FSwordSwing Swing;
	if (!SwingAtDragon(*this, SpineDistance, Swing))
	{
		return false;
	}
	AddInfo(FString::Printf(TEXT("Sword landed with the spine %.0f cm ahead: bone %s, HP %.0f -> %.0f"), SpineDistance, *Swing.FirstHit.BoneName.ToString(), Swing.DragonHPBefore, Swing.DragonHPAfter));
	TestEqual(TEXT("One swing hits the dragon once"), Swing.DragonHits, 1);
	TestTrue(TEXT("The swing lowers the dragon's HP"), Swing.DragonHPAfter < Swing.DragonHPBefore);
	TestFalse(TEXT("The hit result names the bone it struck"), Swing.FirstHit.BoneName.IsNone());
	if (TestEqual(TEXT("The swing cuts once"), Swing.SlashCues.Num(), 1))
	{
		const FGameplayCueParameters& Cut = Swing.SlashCues[0].Parameters;
		TestEqual(TEXT("The cut is in the frame of the hit"), Swing.SlashCues[0].Frame, Swing.HitFrame);
		TestEqual(TEXT("The cut is where the sword struck"), FVector(Cut.Location), FVector(Swing.FirstHit.ImpactPoint), 1.f);
		const FHitResult* CutHit = Cut.EffectContext.GetHitResult();
		TestTrue(TEXT("The cue holds the hit"), CutHit && CutHit->BoneName == Swing.FirstHit.BoneName);
	}
	return true;
}

bool FBFSwordMissTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	FSwordSwing Swing;
	if (!SwingAtDragon(*this, 5000.f, Swing))
	{
		return false;
	}
	TestEqual(TEXT("The swing misses"), Swing.DragonHits, 0);
	TestEqual(TEXT("A miss cuts nothing"), Swing.SlashCues.Num(), 0);
	return true;
}

bool FBFBossTurnClipByAngleTest::RunTest(const FString& Parameters)
{
	using namespace BFBossCombatTestData;

	// A turn up to TurnSmallMaxAngle plays the small (45-degree) clip of its side, a larger one the 90-degree clip.
	// Either way the warp ends the turn on the target. The angles come from the locomotion asset, so retuning keeps the test valid.
	constexpr float TargetDistance = 1500.f;
	struct FCase
	{
		bool bSmall;
		bool bRight;
		// The target goes over to the dragon's left this long after the turn starts. The turn keeps the facing chosen at its start.
		TOptional<float> TargetMovesAt = {};
	};
	for (const FCase& Case : { FCase{ true, true }, FCase{ true, false }, FCase{ false, false }, FCase{ false, true, 0.8f }, FCase{ false, true, 2.f } })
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
		const UAnimMontage* Expected = Case.bSmall ? (Case.bRight ? Settings->TurnSmallRightMontage.Get() : Settings->TurnSmallLeftMontage.Get())
			: (Case.bRight ? Settings->TurnRightMontage.Get() : Settings->TurnLeftMontage.Get());
		if (!TestNotNull(TEXT("The expected turn montage is set"), Expected))
		{
			return false;
		}
		const float Angle = (Case.bRight ? 1.f : -1.f) * (Case.bSmall ? 0.5f * (Settings->TurnStartAngle + Settings->TurnSmallMaxAngle) : FMath::Min(Settings->TurnSmallMaxAngle + 30.f, 170.f));
		const float StartYaw = Scene.Dragon->GetActorRotation().Yaw;
		const auto PlaceTarget = [&Scene, StartYaw](float Degrees)
		{
			Scene.Target->SetActorLocation(Scene.Dragon->GetActorLocation() + FRotator(0.f, StartYaw + Degrees, 0.f).Vector() * TargetDistance);
		};
		PlaceTarget(Angle);
		TestTrue(TEXT("The dragon starts a turn toward the target"), Scene.Locomotion->TurnToward(Scene.Target) == EBFBossMoveResult::Turning);
		UAnimInstance* AnimInstance = Scene.Dragon->GetMesh()->GetAnimInstance();
		TestTrue(FString::Printf(TEXT("A %.1f-degree turn plays %s"), Angle, *GetNameSafe(Expected)), AnimInstance->Montage_IsPlaying(Expected));
		bool bMoved = false;
		for (int32 Frame = 0; Frame < 600 && AnimInstance->Montage_IsPlaying(Expected); ++Frame)
		{
			if (Case.TargetMovesAt && !bMoved && Frame * TickSeconds >= *Case.TargetMovesAt)
			{
				bMoved = true;
				PlaceTarget(-100.f);
			}
			Tick(World);
		}
		TestFalse(TEXT("The turn montage ends"), AnimInstance->Montage_IsPlaying(Expected));
		TestEqual(TEXT("The target moved during the turn"), bMoved, Case.TargetMovesAt.IsSet());
		const float EndError = FRotator::NormalizeAxis(Scene.Dragon->GetActorRotation().Yaw - (StartYaw + Angle));
		AddInfo(FString::Printf(TEXT("%s, %.1f degrees, target moves at %.1f s: end error %.2f degrees"), *GetNameSafe(Expected), Angle, Case.TargetMovesAt.Get(-1.f), EndError));
		TestEqual(TEXT("The turn ends facing where the target was at its start"), EndError, 0.f, 1.f);
		if (bMoved)
		{
			const float YawToTarget = Scene.Locomotion->GetSignedYawTo(Scene.Target);
			TestTrue(TEXT("The next turn goes toward the moved target"), Scene.Locomotion->TurnToward(Scene.Target) == EBFBossMoveResult::Turning);
			TestTrue(FString::Printf(TEXT("The next turn goes the short way (%.2f degrees)"), YawToTarget),
				AnimInstance->Montage_IsPlaying(YawToTarget > 0.f ? Settings->TurnRightMontage : Settings->TurnLeftMontage));
		}
	}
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
	UBFBossAttackDefinition* EmptyEntry = NewObject<UBFBossAttackDefinition>();
	EmptyEntry->HitAttack = First;
	EmptyEntry->WindowHitAttacks = { nullptr };
	TestTrue(TEXT("An empty entry uses HitAttack"), EmptyEntry->GetHitAttackForWindow(0) == First);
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
