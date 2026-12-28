#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFAnimNotify_BossProjectile.h"
#include "Boss/BFBossAnimInstance.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossWatchSettings.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Tests/BFTestBossAttacks.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonWatchAttackTest, "BossFight.Dragon.Watch.AttacksAreTheSame",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonWatchRecoveryTest, "BossFight.Dragon.Watch.ComesBackAfterTheFollowThrough",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonWatchStateTest, "BossFight.Dragon.Watch.OnlyBetweenAttacks",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonWatchTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const WatchPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_LookAt_Watch.DA_Dragon_LookAt_Watch");
	const TCHAR* const SwipePath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_RightClawSwipe.DA_Dragon_Attack_RightClawSwipe");
	constexpr float TickSeconds = 1.f / 60.f;
	// Farther apart than a floor of FBFTestWorld::StandOnFloor is wide.
	constexpr double DragonSpacing = 70000.0;
	const FName HeadBone = TEXT("Head");
	const FName BodyBones[] = { TEXT("MetaCarpals_l"), TEXT("MetaCarpals_r"), TEXT("Ball_l"), TEXT("Tail_05") };

	// Dragons that do the same thing on the same clock, each with a player of its own at the same place.
	struct FWatchScene
	{
		// Follows the player between attacks.
		static constexpr int32 Watching = 0;
		// Turns its head only in the attacks' windows.
		static constexpr int32 WindowsOnly = 1;
		// Plays the clips alone.
		static constexpr int32 ClipOnly = 2;

		FBFTestWorld World;
		TArray<ABFBossCharacter*> Dragons;
		TArray<ABFTrainingDummy*> Players;

		bool Spawn(FAutomationTestBase& Test, const FVector& PlayerPlace)
		{
			UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
			if (!Test.TestNotNull(TEXT("The dragon loads"), DragonClass))
			{
				return false;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			FActorSpawnParameters DragonParams = Params;
			DragonParams.CustomPreSpawnInitialization = [](AActor* Actor)
			{
				ABFBossCharacter* Boss = CastChecked<ABFBossCharacter>(Actor);
				Boss->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
				Boss->bStartAIOnBeginPlay = false;
			};
			for (int32 Index = 0; Index < 3; ++Index)
			{
				const FVector Place(0.0, Index * DragonSpacing, 0.0);
				ABFTrainingDummy* Player = World.Get()->SpawnActor<ABFTrainingDummy>(ABFTrainingDummy::StaticClass(), FTransform(Place + PlayerPlace), Params);
				ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform(Place), DragonParams);
				if (!Test.TestNotNull(TEXT("The player spawns"), Player) || !Test.TestNotNull(TEXT("The dragon spawns"), Dragon) || !Test.TestNotNull(TEXT("The dragon has its anim instance"), Anim(*Dragon)))
				{
					return false;
				}
				Player->GetCharacterMovement()->GravityScale = 0.f;
				Player->SetActorEnableCollision(false);
				for (const FName Bone : BodyBones)
				{
					Test.TestTrue(FString::Printf(TEXT("The dragon has the bone %s"), *Bone.ToString()), Dragon->GetMesh()->GetBoneIndex(Bone) != INDEX_NONE);
				}
				if (!Test.TestTrue(TEXT("The dragon stands on a floor"), World.StandOnFloor(*Dragon)))
				{
					return false;
				}
				Anim(*Dragon)->SetLookAtTarget(Player);
				Dragons.Add(Dragon);
				Players.Add(Player);
			}
			World.Spawn<APlayerController>()->Possess(Players[Watching]);
			Dragons[Watching]->GetCombat()->SetEngagedWithoutTree(true);
			Anim(*Dragons[ClipOnly])->SetLookAtEnabled(false);
			return true;
		}

		static UBFBossAnimInstance* Anim(const ABFBossCharacter& Dragon) { return Cast<UBFBossAnimInstance>(Dragon.GetMesh()->GetAnimInstance()); }
		UBFBossAnimInstance* Anim(int32 Index) const { return Anim(*Dragons[Index]); }

		void Tick(int32 Frames = 1)
		{
			for (int32 Frame = 0; Frame < Frames; ++Frame)
			{
				++GFrameCounter;
				World.Get()->Tick(LEVELTICK_All, TickSeconds);
			}
		}

		bool TestOnGround(FAutomationTestBase& Test) const
		{
			bool bAll = true;
			for (int32 Index = 0; Index < Dragons.Num(); ++Index)
			{
				bAll &= Test.TestTrue(FString::Printf(TEXT("Dragon %d stands on the ground"), Index), Dragons[Index]->GetCharacterMovement()->IsMovingOnGround());
			}
			return bAll;
		}

		// Ticks until the head has turned to its yaw limit and rests there. False if it never does.
		bool TurnToLimit(const UBFBossWatchSettings& Settings)
		{
			constexpr float MaxSeconds = 30.f;
			const UBFBossAnimInstance* Watcher = Anim(Watching);
			for (float Seconds = 0.f; Seconds < MaxSeconds; Seconds += TickSeconds)
			{
				Tick();
				if (Watcher->LookAtAlpha == Settings.Weight && Watcher->LookAtYaw == Settings.Limits.YawLimitDegrees)
				{
					return true;
				}
			}
			return false;
		}

		FTransform Bone(int32 Index, FName Name) const { return Dragons[Index]->GetMesh()->GetSocketTransform(Name, RTS_World).GetRelativeTransform(Dragons[Index]->GetActorTransform()); }
		// What the look-at turns the head by.
		FQuat HeadTurn(int32 Index) const { return Bone(Index, HeadBone).GetRotation() * Bone(ClipOnly, HeadBone).GetRotation().Inverse(); }
		// The turn that the maximum speed is about. HeadTurn also has the part that holds the aim against the clip's own head motion.
		FVector2D ShownTurn(int32 Index) const
		{
			const UBFBossAnimInstance* Turning = Anim(Index);
			return FVector2D(Turning->LookAtYaw, Turning->LookAtPitch) * Turning->LookAtAlpha;
		}
	};

	// The first moment of the attack that can hurt: a hit window, a breath or a single shot.
	float FindFirstDanger(const UAnimMontage& Montage)
	{
		float First = UBFBossAttackAbility::FindFirstAttackStart(Montage);
		for (const FAnimNotifyEvent& Notify : Montage.Notifies)
		{
			if (Notify.Notify && Notify.Notify->IsA<UBFAnimNotify_BossProjectile>())
			{
				First = First < 0.f ? Notify.GetTriggerTime() : FMath::Min(First, Notify.GetTriggerTime());
			}
		}
		return First;
	}

	float FindLastDanger(const UAnimMontage& Montage)
	{
		TArray<FFloatInterval> Intervals;
		UBFBossAttackAbility::FindAttackIntervals(Montage, Intervals);
		float Last = -1.f;
		for (const FFloatInterval& Interval : Intervals)
		{
			Last = FMath::Max(Last, Interval.Max);
		}
		for (const FAnimNotifyEvent& Notify : Montage.Notifies)
		{
			if (Notify.Notify && Notify.Notify->IsA<UBFAnimNotify_BossProjectile>())
			{
				Last = FMath::Max(Last, Notify.GetTriggerTime());
			}
		}
		return Last;
	}
}

bool FBFDragonWatchAttackTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonWatchTestData;

	constexpr float SecondsAfterHit = 0.5f;
	constexpr double SamePlace = 0.1;
	constexpr double SameAim = 0.5;
	constexpr double SpeedSlack = 0.1;

	const UBFBossWatchSettings* Settings = LoadObject<UBFBossWatchSettings>(nullptr, WatchPath);
	if (!TestNotNull(TEXT("The watch settings load"), Settings))
	{
		return false;
	}
	// Past the yaw limit, so that the head has the farthest to go back when the attack starts. The head is in front of the dragon's middle, so
	// the angle at the head is larger still.
	const FVector PlayerPlace = FRotator(0.f, FMath::Min(Settings->Limits.YawLimitDegrees + 10.f, 170.f), 0.f).Vector() * 1800.0;
	for (const UBFBossAttackDefinition* Attack : BFTestBossAttacks::LoadDragonAttacks(*this))
	{
		const FString Name = Attack->GetName();
		const float FirstHit = FindFirstDanger(*Attack->Montage);
		FWatchScene Scene;
		if (!TestTrue(FString::Printf(TEXT("%s can hit"), *Name), FirstHit > 0.f) || !Scene.Spawn(*this, PlayerPlace))
		{
			continue;
		}
		const UBFBossAnimInstance* Watching = Scene.Anim(FWatchScene::Watching);
		if (!TestTrue(FString::Printf(TEXT("%s: the head follows the player to its limit before the attack"), *Name), Scene.TurnToLimit(*Settings)) || !Scene.TestOnGround(*this))
		{
			continue;
		}
		for (int32 Index = 0; Index < Scene.Dragons.Num(); ++Index)
		{
			// The same roll for an attack with an optional link.
			FMath::RandInit(1);
			TestTrue(FString::Printf(TEXT("%s starts"), *Name), Scene.Dragons[Index]->GetCombat()->StartAttack(Scene.Players[Index], Attack));
		}

		bool bAims = false;
		bool bHandsOver = false;
		double Speed = 0.0;
		// From the opening of a window that takes over from the watch until the window has its full weight.
		double HandoverSpeed = 0.0;
		double AimSpeed = 0.0;
		double AimSpeedWithoutWatch = 0.0;
		double BodyApart = 0.0;
		double HeadApart = 0.0;
		double AimApart = 0.0;
		float ReleaseSeconds = -1.f;
		float SameAimSeconds = 0.f;
		float WeightAtHit = -1.f;
		bool bAimsAtHit = false;
		FVector2D Turn = Scene.ShownTurn(FWatchScene::Watching);
		FVector2D TurnWithoutWatch = Scene.ShownTurn(FWatchScene::WindowsOnly);
		const float Rate = Attack->PlayRate * Attack->Montage->RateScale;
		for (int32 Frame = 1; Frame < 1200; ++Frame)
		{
			Scene.Tick();
			const float Position = Watching->Montage_GetPosition(Attack->Montage);
			const FVector2D NewTurn = Scene.ShownTurn(FWatchScene::Watching);
			const FVector2D NewTurnWithoutWatch = Scene.ShownTurn(FWatchScene::WindowsOnly);
			const double Apart = FMath::RadiansToDegrees(Scene.HeadTurn(FWatchScene::Watching).AngularDistance(Scene.HeadTurn(FWatchScene::WindowsOnly)));
			bAims |= Watching->IsLookAtWindowOpen();
			(bAims ? AimSpeed : Speed) = FMath::Max(bAims ? AimSpeed : Speed, FVector2D::Distance(Turn, NewTurn) / TickSeconds);
			bHandsOver |= bAims && ReleaseSeconds < 0.f && HandoverSpeed == 0.0;
			if (bHandsOver)
			{
				HandoverSpeed = FMath::Max(HandoverSpeed, FVector2D::Distance(Turn, NewTurn) / TickSeconds);
				bHandsOver = Watching->LookAtAlpha < 1.f;
			}
			AimSpeedWithoutWatch = FMath::Max(AimSpeedWithoutWatch, FVector2D::Distance(TurnWithoutWatch, NewTurnWithoutWatch) / TickSeconds);
			if (bAims && Apart > SameAim)
			{
				SameAimSeconds = (Frame + 1) * TickSeconds;
			}
			for (const FName Bone : BodyBones)
			{
				BodyApart = FMath::Max(BodyApart, FVector::Dist(Scene.Bone(FWatchScene::Watching, Bone).GetLocation(), Scene.Bone(FWatchScene::WindowsOnly, Bone).GetLocation()));
			}
			Turn = NewTurn;
			TurnWithoutWatch = NewTurnWithoutWatch;
			if (ReleaseSeconds < 0.f && Watching->LookAtAlpha == 0.f)
			{
				ReleaseSeconds = Frame * TickSeconds;
			}
			if (Position >= FirstHit)
			{
				if (WeightAtHit < 0.f)
				{
					WeightAtHit = Watching->LookAtAlpha;
					bAimsAtHit = bAims;
				}
				HeadApart = FMath::Max(HeadApart, FVector::Dist(Scene.Bone(FWatchScene::Watching, HeadBone).GetLocation(), Scene.Bone(FWatchScene::WindowsOnly, HeadBone).GetLocation()));
				AimApart = FMath::Max(AimApart, Apart);
			}
			if (Position >= FirstHit + SecondsAfterHit * Rate)
			{
				break;
			}
		}
		AddInfo(FString::Printf(TEXT("TABLE watch|%s|windup_s=%.3f|release_s=%.3f|weight_at_hit=%.2f|body_apart_cm=%.4f|head_apart_cm=%.4f|aim_apart_deg=%.4f|release_speed=%.1f|handover_speed=%.1f|aim_speed=%.1f|aim_speed_without_watch=%.1f|same_aim_s=%.3f"), *Name,
			FirstHit / Rate, ReleaseSeconds, WeightAtHit, BodyApart, HeadApart, AimApart, Speed, HandoverSpeed, AimSpeed, AimSpeedWithoutWatch, SameAimSeconds));
		TestTrue(FString::Printf(TEXT("%s reaches its hit"), *Name), WeightAtHit >= 0.f);
		if (!bAimsAtHit)
		{
			TestEqual(FString::Printf(TEXT("%s: the head has let go of the player when the attack can hit"), *Name), WeightAtHit, 0.f);
		}
		TestTrue(FString::Printf(TEXT("%s: letting go keeps the head's maximum speed (%.1f degrees a second)"), *Name, Speed), Speed <= Settings->MaxTurnDegreesPerSecond + SpeedSlack);
		TestTrue(FString::Printf(TEXT("%s: taking over from the watch keeps the head's maximum speed (%.1f degrees a second)"), *Name, HandoverSpeed),
			HandoverSpeed <= Settings->MaxTurnDegreesPerSecond + SpeedSlack);
		TestTrue(FString::Printf(TEXT("%s: the aim is no faster than the maximum or than it is without the watch (%.1f and %.1f degrees a second)"), *Name, AimSpeed, AimSpeedWithoutWatch),
			AimSpeed <= FMath::Max<double>(Settings->MaxTurnDegreesPerSecond, AimSpeedWithoutWatch) + SpeedSlack);
		TestTrue(FString::Printf(TEXT("%s: the body moves as it does without the watch (%.4f cm)"), *Name, BodyApart), BodyApart <= SamePlace);
		TestTrue(FString::Printf(TEXT("%s: the head is where it is without the watch (%.4f cm)"), *Name, HeadApart), HeadApart <= SamePlace);
		TestTrue(FString::Printf(TEXT("%s: the head aims where it does without the watch (%.4f degrees)"), *Name, AimApart), AimApart <= SameAim);
	}
	return true;
}

bool FBFDragonWatchRecoveryTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonWatchTestData;

	// The user picked these two (spec Q-136, 2026-12-28): the head comes down from the sky, or looks down in the middle of the roar.
	const TSet<FString> StaysOnTheClip = { TEXT("DA_Dragon_Attack_LineBreath"), TEXT("DA_Dragon_Attack_Roar") };
	constexpr double SamePlace = 0.1;
	constexpr int32 FramesAfterAttack = 30;

	TSet<FString> Off;
	for (const UBFBossAttackDefinition* Attack : BFTestBossAttacks::LoadDragonAttacks(*this))
	{
		const FString Name = Attack->GetName();
		if (!Attack->bWatchAfterFollowThrough)
		{
			Off.Add(Name);
		}
		TestTrue(FString::Printf(TEXT("%s: the follow-through ends after the last strike and the last shot"), *Name), Attack->FollowThroughEnd > FindLastDanger(*Attack->Montage));

		FWatchScene Scene;
		if (!Scene.Spawn(*this, FVector(1500.0, 800.0, 0.0)))
		{
			continue;
		}
		Scene.Tick(3);
		for (int32 Index = 0; Index < Scene.Dragons.Num(); ++Index)
		{
			// The same roll for an attack with an optional link.
			FMath::RandInit(1);
			TestTrue(FString::Printf(TEXT("%s starts"), *Name), Scene.Dragons[Index]->GetCombat()->StartAttack(Scene.Players[Index], Attack));
		}
		const UBFBossAnimInstance* Watching = Scene.Anim(FWatchScene::Watching);
		const UBFBossAnimInstance* WindowsOnly = Scene.Anim(FWatchScene::WindowsOnly);
		const UBFBossCombatComponent* Combat = Scene.Dragons[FWatchScene::Watching]->GetCombat();
		const float FirstDanger = FindFirstDanger(*Attack->Montage);
		bool bInDanger = false;
		bool bOver = false;
		bool bCalmInAttack = false;
		double Apart = 0.0;
		float WeightApart = 0.f;
		float WeightAtOver = -1.f;
		float WeightAtEnd = -1.f;
		float LargestDrop = 0.f;
		float Weight = Watching->LookAtAlpha;
		for (int32 Frame = 0, After = 0; Frame < 1200 && After < FramesAfterAttack; ++Frame)
		{
			Scene.Tick();
			const bool bAttacking = Combat->IsAttacking();
			const float Position = Watching->Montage_GetPosition(Attack->Montage);
			bInDanger |= Position >= FirstDanger;
			if (!bOver && Position >= Attack->FollowThroughEnd)
			{
				bOver = true;
				WeightAtOver = Weight;
			}
			// An attack that keeps the head on the clip keeps it there until it ends.
			if (bInDanger && bAttacking && (!bOver || !Attack->bWatchAfterFollowThrough))
			{
				WeightApart = FMath::Max(WeightApart, FMath::Abs(Watching->LookAtAlpha - WindowsOnly->LookAtAlpha));
				Apart = FMath::Max(Apart, FVector::Dist(Scene.Bone(FWatchScene::Watching, HeadBone).GetLocation(), Scene.Bone(FWatchScene::WindowsOnly, HeadBone).GetLocation()));
				for (const FName Bone : BodyBones)
				{
					Apart = FMath::Max(Apart, FVector::Dist(Scene.Bone(FWatchScene::Watching, Bone).GetLocation(), Scene.Bone(FWatchScene::WindowsOnly, Bone).GetLocation()));
				}
			}
			if (bOver && Attack->bWatchAfterFollowThrough)
			{
				LargestDrop = FMath::Max(LargestDrop, Weight - Watching->LookAtAlpha);
			}
			Weight = Watching->LookAtAlpha;
			if (bAttacking)
			{
				bCalmInAttack |= Combat->CanWatchTarget();
				WeightAtEnd = Weight;
			}
			else
			{
				++After;
			}
		}
		AddInfo(FString::Printf(TEXT("TABLE recovery|%s|watches=%d|apart_cm=%.4f|weight_at_over=%.2f|weight_at_end=%.2f|largest_drop=%.4f"), *Name, Attack->bWatchAfterFollowThrough ? 1 : 0, Apart,
			WeightAtOver, WeightAtEnd, LargestDrop));
		TestTrue(FString::Printf(TEXT("%s reaches the end of its follow-through and ends"), *Name), bOver && !Combat->IsAttacking());
		TestTrue(FString::Printf(TEXT("%s: the bones are where they are without the watch (%.4f cm)"), *Name, Apart), Apart <= SamePlace);
		TestEqual(FString::Printf(TEXT("%s: the head turns only for the attack's windows"), *Name), WeightApart, 0.f);
		TestFalse(FString::Printf(TEXT("%s: the calm that the idle voice waits for does not come before the attack ends"), *Name), bCalmInAttack);
		if (Attack->bWatchAfterFollowThrough)
		{
			TestTrue(FString::Printf(TEXT("%s: the head comes back to the player before the attack ends (weight %.2f)"), *Name, WeightAtEnd), WeightAtEnd > WeightAtOver);
			TestTrue(FString::Printf(TEXT("%s: the head does not let go again, also as the attack ends (%.4f)"), *Name, LargestDrop), LargestDrop <= UE_KINDA_SMALL_NUMBER);
		}
	}
	TestTrue(FString::Printf(TEXT("The attacks that keep the head on the clip: %s"), *FString::Join(Off, TEXT(", "))), Off.Num() == StaysOnTheClip.Num() && Off.Includes(StaysOnTheClip));
	return true;
}

bool FBFDragonWatchStateTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonWatchTestData;

	FWatchScene Scene;
	if (!Scene.Spawn(*this, FVector(1500.0, 800.0, 0.0)))
	{
		return false;
	}
	ABFBossCharacter* Dragon = Scene.Dragons[FWatchScene::Watching];
	const UBFBossCombatComponent* Combat = Dragon->GetCombat();
	UAbilitySystemComponent* DragonASC = Dragon->GetAbilitySystemComponent();
	UAbilitySystemComponent* PlayerASC = Scene.Players[FWatchScene::Watching]->GetAbilitySystemComponent();
	Scene.Tick(3);
	TestTrue(TEXT("The dragon watches between attacks"), Combat->CanWatchTarget());
	TestFalse(TEXT("A dragon that has not noticed the player does not watch"), Scene.Dragons[FWatchScene::WindowsOnly]->GetCombat()->CanWatchTarget());

	PlayerASC->AddLooseGameplayTag(BFGameplayTags::State_Dead);
	TestFalse(TEXT("The dragon lets go of a dead player"), Combat->CanWatchTarget());
	PlayerASC->RemoveLooseGameplayTag(BFGameplayTags::State_Dead);

	DragonASC->AddLooseGameplayTag(BFGameplayTags::State_Dead);
	TestFalse(TEXT("A dead dragon does not watch"), Combat->CanWatchTarget());
	DragonASC->RemoveLooseGameplayTag(BFGameplayTags::State_Dead);

	Dragon->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	TestFalse(TEXT("A flying dragon does not watch"), Combat->CanWatchTarget());
	Dragon->GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	// A stagger, a take-off or an entrance is a montage that is neither the walk nor a turn.
	UAnimMontage* Entrance = LoadObject<UAnimMontage>(nullptr, TEXT("/Game/_BossFight/Dragon/Montages/AM_Dragon_Equip.AM_Dragon_Equip"));
	if (TestNotNull(TEXT("The entrance loads"), Entrance))
	{
		Scene.Anim(FWatchScene::Watching)->Montage_Play(Entrance);
		TestFalse(TEXT("The dragon does not watch in a montage of its own"), Combat->CanWatchTarget());
		Scene.Anim(FWatchScene::Watching)->Montage_Stop(0.f);
	}
	Scene.Tick();
	TestTrue(TEXT("The dragon watches again"), Combat->CanWatchTarget());

	// The same states let go in the part of an attack in which the dragon watches again.
	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, SwipePath);
	if (!TestNotNull(TEXT("The swipe loads"), Attack) || !TestTrue(TEXT("The swipe starts"), Dragon->GetCombat()->StartAttack(Scene.Players[FWatchScene::Watching], Attack)))
	{
		return false;
	}
	const UBFBossAnimInstance* Anim = Scene.Anim(FWatchScene::Watching);
	for (int32 Frame = 0; Frame < 600 && Anim->Montage_GetPosition(Attack->Montage) < Attack->FollowThroughEnd; ++Frame)
	{
		Scene.Tick();
	}
	TestTrue(TEXT("The dragon can watch after the follow-through"), Combat->CanWatchTargetInAttack());

	PlayerASC->AddLooseGameplayTag(BFGameplayTags::State_Dead);
	TestFalse(TEXT("The dragon lets go of a player that dies in the attack"), Combat->CanWatchTargetInAttack());
	PlayerASC->RemoveLooseGameplayTag(BFGameplayTags::State_Dead);

	DragonASC->AddLooseGameplayTag(BFGameplayTags::State_Dead);
	TestFalse(TEXT("A dragon that dies in the attack does not watch"), Combat->CanWatchTargetInAttack());
	DragonASC->RemoveLooseGameplayTag(BFGameplayTags::State_Dead);

	Dragon->GetCharacterMovement()->SetMovementMode(MOVE_Flying);
	TestFalse(TEXT("A dragon in the air does not watch in the attack"), Combat->CanWatchTargetInAttack());
	Dragon->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	TestTrue(TEXT("The attack has run on all the while"), Combat->CanWatchTargetInAttack());
	return true;
}

#endif
