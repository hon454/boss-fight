#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFAnimNotifyState_HitWindow.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimMontage.h"
#include "Animation/Skeleton.h"
#include "Boss/BFAnimNotifyState_BossProjectile.h"
#include "Boss/BFAnimNotify_BossProjectile.h"
#include "Boss/BFBossAnimInstance.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossBodyPushOutComponent.h"
#include "Boss/BFBossBodyPushOutRules.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossHitReactionSettings.h"
#include "Boss/BFBossProjectileComponent.h"
#include "Boss/BFBossProjectileDefinition.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFBoneSweepRules.h"
#include "Combat/BFDamageApplication.h"
#include "Combat/BFHitSweepComponent.h"
#include "Combat/BFLockOnTargeting.h"
#include "Components/CapsuleComponent.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameplayEffect.h"
#include "HAL/IConsoleManager.h"
#include "Misc/DataValidation.h"
#include "PhysicsEngine/BodyInstance.h"
#include "StateTreeExecutionTypes.h"
#include "StateTreeInstanceData.h"
#include "Tests/BFTestBossAttacks.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonHitReactionSettingsTest, "BossFight.Dragon.HitReaction.Settings",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonHitReactionPartsTest, "BossFight.Dragon.HitReaction.EachPartIsPushedAndReturns",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonHitReactionStackTest, "BossFight.Dragon.HitReaction.HitsInARowStayWithinTheLimit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonHitReactionAttackTest, "BossFight.Dragon.HitReaction.AttacksHitWhereTheClipHits",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonHitReactionKneesTest, "BossFight.Dragon.HitReaction.KneesDoNotSnap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonHitReactionSweepTest, "BossFight.Dragon.HitReaction.SweepsFollowTheClip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonHitReactionLinkTest, "BossFight.Dragon.HitReaction.SkippedShotKeepsTheFlinch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonHitReactionGazeTest, "BossFight.Dragon.HitReaction.GazeAndLockOnIgnoreTheFlinch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonHitReactionPushTest, "BossFight.Dragon.HitReaction.DoesNotPushThePlayer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonHitReactionNoneTest, "BossFight.Dragon.HitReaction.NoneWithoutDamageOrInDeathOrEntrance",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonHitReactionChoiceTest, "BossFight.Dragon.HitReaction.NextAttacksAreTheSame",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonHitReactionTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const SettingsPath = TEXT("/Game/_BossFight/Dragon/HitReaction/DA_Dragon_HitReaction.DA_Dragon_HitReaction");
	const TCHAR* const DamageEffectPath = TEXT("/Game/_BossFight/Shared/GE_Damage.GE_Damage_C");
	const TCHAR* const PlayerAttackPath = TEXT("/Game/_BossFight/Player/Data/DA_Player_AttackLight_{0}.DA_Player_AttackLight_{0}");
	const TCHAR* const MontagePath = TEXT("/Game/_BossFight/Dragon/Montages/AM_Dragon_{0}.AM_Dragon_{0}");
	const TCHAR* const BossAttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_{0}.DA_Dragon_Attack_{0}");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float ManyHP = 1000000.f;
	constexpr double SwordHeight = 150.0;
	// Far enough apart that no dragon reaches another.
	constexpr double DragonSpacing = 30000.0;
	constexpr double BoneLengthTolerance = 0.1;
	const FName LegEnds[] = { TEXT("Hand_l"), TEXT("Hand_r"), TEXT("Tarsus_l"), TEXT("Tarsus_r") };

	// One way to hit the dragon: the struck bone, where the attacker stands from a bone (level, ahead and to the right of the dragon),
	// the bone the spec measures, and how far light attacks 1 and 3 move it there. A distance of 0 is not in the spec's table.
	struct FPart
	{
		const TCHAR* Name;
		FName Struck;
		FName Near;
		FVector2D Offset;
		FName Measured;
		double Light;
		double Third;
	};
	const FPart Parts[] = {
		{ TEXT("Head"), TEXT("Head"), TEXT("Head"), FVector2D(89.0, -179.0), TEXT("Head"), 62.0, 124.0 },
		{ TEXT("Foreleg L"), TEXT("Hand_l"), TEXT("Hand_l"), FVector2D(0.0, -130.0), TEXT("Lowerarm_l"), 43.0, 83.0 },
		{ TEXT("Foreleg R"), TEXT("Lowerarm_r"), TEXT("Hand_r"), FVector2D(0.0, 130.0), TEXT("Lowerarm_r"), 0.0, 0.0 },
		{ TEXT("Belly"), TEXT("Spine_01"), TEXT("Spine_01"), FVector2D(1.0, 0.0), TEXT("Spine_03"), 42.0, 68.0 },
		{ TEXT("Hind leg L"), TEXT("Tarsus_l"), TEXT("Ball_l"), FVector2D(-26.0, -86.0), TEXT("Calf_l"), 49.0, 91.0 },
		{ TEXT("Hind leg R"), TEXT("Tarsus_r"), TEXT("Ball_r"), FVector2D(-26.0, 86.0), TEXT("Calf_r"), 0.0, 0.0 },
		{ TEXT("Tail"), TEXT("Tail_02"), TEXT("Tail_02"), FVector2D(0.0, -230.0), TEXT("Tail_05"), 113.0, 199.0 },
		{ TEXT("Wing L"), TEXT("Wing_01_l"), TEXT("Wing_01_l"), FVector2D(0.0, -300.0), TEXT("Wing_02_l"), 0.0, 0.0 },
		{ TEXT("Wing R"), TEXT("Wing_01_r"), TEXT("Wing_01_r"), FVector2D(0.0, 300.0), TEXT("Wing_02_r"), 0.0, 0.0 },
	};

	// Dragons that do the same thing on the same clock. The first is never hit, so it shows the animation.
	struct FHerd
	{
		FBFTestWorld World;
		TArray<ABFBossCharacter*> Dragons;
		TArray<ABFTrainingDummy*> Players;
		TSubclassOf<UGameplayEffect> DamageEffect;
		const UBFAttackDefinition* PlayerAttacks[3] = {};
		float FrameSeconds = TickSeconds;
		// For a long run that reads nothing but the pose. The physics bodies take the pose only when a hit reads them, and what is only
		// seen, heard or shot does not run. The measured numbers stay the same to the last digit (Q-140).
		bool bPoseOnly = false;

		~FHerd()
		{
			if (CuesOff)
			{
				CuesOff->Set(CuesOffBefore, ECVF_SetByCode);
			}
		}

		bool Spawn(FAutomationTestBase& Test, int32 Count, bool bStartAI = false)
		{
			if (bPoseOnly)
			{
				// Every hit and every breath of fire would leave decals, sounds and particles that tick.
				CuesOff = IConsoleManager::Get().FindConsoleVariable(TEXT("AbilitySystem.DisableGameplayCues"));
				if (!Test.TestNotNull(TEXT("The engine has the switch of the gameplay cues"), CuesOff))
				{
					return false;
				}
				CuesOffBefore = CuesOff->GetInt();
				CuesOff->Set(1, ECVF_SetByCode);
			}
			UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
			DamageEffect = LoadClass<UGameplayEffect>(nullptr, DamageEffectPath);
			for (int32 Index = 0; Index < UE_ARRAY_COUNT(PlayerAttacks); ++Index)
			{
				PlayerAttacks[Index] = LoadObject<UBFAttackDefinition>(nullptr, *FString::Format(PlayerAttackPath, { Index + 1 }));
				if (!Test.TestNotNull(TEXT("The player's light attack loads"), PlayerAttacks[Index]))
				{
					return false;
				}
			}
			if (!Test.TestNotNull(TEXT("The dragon loads"), DragonClass) || !Test.TestNotNull(TEXT("The damage effect loads"), DamageEffect.Get()))
			{
				return false;
			}
			for (int32 Index = 0; Index < Count; ++Index)
			{
				const FVector Place(0.0, Index * DragonSpacing, 0.0);
				FActorSpawnParameters Params;
				Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				ABFTrainingDummy* Player = World.Get()->SpawnActor<ABFTrainingDummy>(ABFTrainingDummy::StaticClass(), FTransform(Place + FVector(900.0, 0.0, 0.0)), Params);
				Params.CustomPreSpawnInitialization = [bStartAI](AActor* Actor)
				{
					ABFBossCharacter* Boss = CastChecked<ABFBossCharacter>(Actor);
					Boss->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
					Boss->bStartAIOnBeginPlay = bStartAI;
				};
				ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform(Place), Params);
				if (!Test.TestNotNull(TEXT("The player spawns"), Player) || !Test.TestNotNull(TEXT("The dragon spawns"), Dragon) || !Test.TestNotNull(TEXT("The dragon has its anim instance"), Anim(Dragon)))
				{
					return false;
				}
				Player->GetCharacterMovement()->GravityScale = 0.f;
				Player->SetActorEnableCollision(false);
				// It stands for the attacker and never moves.
				Player->SetActorTickEnabled(false);
				for (UActorComponent* Component : Player->GetComponents())
				{
					Component->SetComponentTickEnabled(false);
				}
				Player->GetAbilitySystemComponent()->SetNumericAttributeBase(UBFCombatAttributeSet::GetAttackPowerAttribute(), 100.f);
				Dragon->GetCharacterMovement()->GravityScale = 0.f;
				if (bPoseOnly)
				{
					Dragon->GetMesh()->KinematicBonesUpdateType = EKinematicBonesUpdateToPhysics::SkipAllBones;
					// The bounds follow every body of the physics asset otherwise, and only drawing reads them.
					Dragon->GetMesh()->bComponentUseFixedSkelBounds = true;
					Dragon->ForEachComponent<USkeletalMeshComponent>(false, [Dragon](USkeletalMeshComponent* Other)
					{
						// The floor shadow copies the pose of the mesh.
						Other->SetComponentTickEnabled(Other == Dragon->GetMesh());
					});
					UBFBossProjectileComponent* Projectiles = Dragon->FindComponentByClass<UBFBossProjectileComponent>();
					if (!Test.TestNotNull(TEXT("The dragon has a projectile component"), Projectiles))
					{
						return false;
					}
					Projectiles->SetComponentTickEnabled(false);
					// The shade on the floor: eight decals that follow the bones.
					for (UDecalComponent* Decal : TInlineComponentArray<UDecalComponent*>(Dragon))
					{
						Decal->DestroyComponent();
					}
				}
				SetHP(*Dragon, ManyHP);
				Anim(Dragon)->SetLookAtTarget(Player);
				Dragons.Add(Dragon);
				Players.Add(Player);
			}
			// The first frames start the idle clip.
			Tick(3);
			return true;
		}

		static UBFBossAnimInstance* Anim(const ABFBossCharacter* Dragon) { return Cast<UBFBossAnimInstance>(Dragon->GetMesh()->GetAnimInstance()); }

		// Every dragon starts the attack and rolls the same for its optional link.
		bool StartAttack(FAutomationTestBase& Test, const UBFBossAttackDefinition& Attack, bool bTakeLink)
		{
			int32 Seed = 1;
			const auto Takes = [&Attack](int32 Value)
			{
				FMath::RandInit(Value);
				return UBFBossAttackAbility::TakesOptionalLink(Attack.OptionalLinkChance, FMath::FRand());
			};
			while (Attack.HasOptionalLink() && Takes(Seed) != bTakeLink)
			{
				++Seed;
			}
			for (int32 Index = 0; Index < Dragons.Num(); ++Index)
			{
				FMath::RandInit(Seed);
				if (!Test.TestTrue(FString::Printf(TEXT("%s starts"), *Attack.GetName()), Dragons[Index]->GetCombat()->StartAttack(Players[Index], &Attack)))
				{
					return false;
				}
				if (Attack.HasOptionalLink())
				{
					const int32 Next = Anim(Dragons[Index])->Montage_GetNextSectionID(Attack.Montage, Attack.Montage->GetSectionIndex(Attack.OptionalLinkFrom));
					Test.TestEqual(FString::Printf(TEXT("%s takes its link"), *Attack.GetName()), Next == Attack.Montage->GetSectionIndex(Attack.OptionalLinkTo), bTakeLink);
				}
			}
			return true;
		}

		static void SetHP(const ABFBossCharacter& Dragon, float HP)
		{
			Dragon.GetAbilitySystemComponent()->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), FMath::Max(HP, 1.f));
			Dragon.GetAbilitySystemComponent()->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), HP);
		}

		void Tick(int32 Frames = 1)
		{
			for (int32 Frame = 0; Frame < Frames; ++Frame)
			{
				++GFrameCounter;
				World.Get()->Tick(LEVELTICK_All, FrameSeconds);
			}
		}

		// Deals the damage of the player's light attack 1 to 3 at the point of the struck body nearest to the attacker.
		// Returns the level direction from the attacker to the point.
		FVector Hit(int32 Index, const FPart& Part, int32 LightAttack)
		{
			ABFBossCharacter* Dragon = Dragons[Index];
			USkeletalMeshComponent* Mesh = Dragon->GetMesh();
			if (bPoseOnly)
			{
				TGuardValue<TEnumAsByte<EKinematicBonesUpdateToPhysics::Type>> Follow(Mesh->KinematicBonesUpdateType, EKinematicBonesUpdateToPhysics::SkipSimulatingBones);
				Mesh->UpdateKinematicBonesToAnim(Mesh->GetComponentSpaceTransforms(), ETeleportType::TeleportPhysics, false);
			}
			const FVector From = FVector::VectorPlaneProject(Mesh->GetBoneLocation(Part.Near) + Dragon->GetActorRotation().RotateVector(FVector(Part.Offset, 0.0)), FVector::UpVector)
				+ FVector::UpVector * (Mesh->GetComponentLocation().Z + SwordHeight);
			const FVector Before = Players[Index]->GetActorLocation();
			Players[Index]->SetActorLocation(From);
			FVector Point = Mesh->GetBoneLocation(Part.Struck);
			float DistanceSquared = 0.f;
			if (const FBodyInstance* Body = Mesh->GetBodyInstance(Part.Struck))
			{
				Body->GetSquaredDistanceToBody(From, DistanceSquared, Point);
			}
			FHitResult Result(Dragon, Mesh, Point, (From - Point).GetSafeNormal());
			Result.TraceStart = From;
			Result.TraceEnd = Point;
			Result.BoneName = Part.Struck;
			BFDamageApplication::ApplyAttackDamage(*Players[Index]->GetAbilitySystemComponent(), *Dragon->GetAbilitySystemComponent(), DamageEffect, *PlayerAttacks[LightAttack - 1], 1.f, &Result);
			Players[Index]->SetActorLocation(Before);
			return Mesh->GetComponentTransform().InverseTransformVectorNoScale((Point - From).GetSafeNormal2D());
		}

		FTransform Bone(int32 Index, FName Name) const { return Dragons[Index]->GetMesh()->GetSocketTransform(Name, RTS_Component); }
		// How much longer or shorter the leg bones are than on the dragon that was not hit.
		double LegStretch(int32 Index) const
		{
			const auto Length = [this](int32 Dragon, FName From, FName To) { return FVector::Dist(Bone(Dragon, From).GetLocation(), Bone(Dragon, To).GetLocation()); };
			double Stretch = 0.0;
			for (const FBFBossHitReactionLeg& Leg : Dragons[0]->HitReaction->Legs)
			{
				Stretch = FMath::Max3(Stretch, FMath::Abs(Length(Index, Leg.UpperBone, Leg.MiddleBone) - Length(0, Leg.UpperBone, Leg.MiddleBone)),
					FMath::Abs(Length(Index, Leg.MiddleBone, Leg.EndBone) - Length(0, Leg.MiddleBone, Leg.EndBone)));
			}
			return Stretch;
		}
		// What the flinch moved the bone by: its place on the dragon that was hit from its place on the one that was not.
		FVector Shift(int32 Index, FName Name) const { return Bone(Index, Name).GetLocation() - Bone(0, Name).GetLocation(); }

	private:
		IConsoleVariable* CuesOff = nullptr;
		int32 CuesOffBefore = 0;
	};

	bool Touches(const ABFBossCharacter& Dragon, const ACharacter& Player, const FVector& Place)
	{
		TArray<FBFPushBody> Bodies;
		Dragon.FindComponentByClass<UBFBossBodyPushOutComponent>()->GetBlockingBodies(Bodies);
		const UCapsuleComponent* Capsule = Player.GetCapsuleComponent();
		const FBFPushCapsule Shape{ Place, Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight_WithoutHemisphere() };
		return Bodies.ContainsByPredicate([&Shape](const FBFPushBody& Body) { return BFBossBodyPushOutRules::PenetrationDepth(Body, Shape) > 0.f; });
	}

	// The tree seeds its random stream from the clock when it starts, and has no setter for it.
	struct FTreeRandom : UStateTreeAIComponent
	{
		static void Seed(UStateTreeAIComponent& Tree, int32 Value) { (Tree.*(&FTreeRandom::InstanceData)).GetMutableExecutionState()->RandomStream.Initialize(Value); }
	};

	// What the montage skips when it takes the attack's optional link.
	FFloatInterval GetSkipped(const UBFBossAttackDefinition& Attack)
	{
		float FromStart = 0.f;
		float FromEnd = 0.f;
		float ToStart = 0.f;
		float ToEnd = 0.f;
		Attack.Montage->GetSectionStartAndEndTime(Attack.Montage->GetSectionIndex(Attack.OptionalLinkFrom), FromStart, FromEnd);
		Attack.Montage->GetSectionStartAndEndTime(Attack.Montage->GetSectionIndex(Attack.OptionalLinkTo), ToStart, ToEnd);
		return FFloatInterval(FromEnd, ToStart);
	}

	struct FAttackRun
	{
		FString Name;
		const UBFBossAttackDefinition* Attack = nullptr;
		bool bTakeLink = false;
	};

	// Every attack in the dragon's data folder, so a new one cannot be left out. An attack with an optional link comes twice.
	TArray<FAttackRun> LoadAttackRuns(FAutomationTestBase& Test)
	{
		TArray<FAttackRun> Runs;
		for (const UBFBossAttackDefinition* Attack : BFTestBossAttacks::LoadDragonAttacks(Test))
		{
			Runs.Add({ Attack->GetName(), Attack });
			if (Attack->HasOptionalLink())
			{
				Runs.Add({ Attack->GetName() + TEXT(" with the link"), Attack, true });
			}
		}
		return Runs;
	}

	const UBFBossAttackDefinition* LoadBossAttack(const TCHAR* Name)
	{
		return LoadObject<UBFBossAttackDefinition>(nullptr, *FString::Format(BossAttackPath, { Name }));
	}
}

bool FBFDragonHitReactionSettingsTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonHitReactionTestData;

	const UBFBossHitReactionSettings* Settings = LoadObject<UBFBossHitReactionSettings>(nullptr, SettingsPath);
	const UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	if (!TestNotNull(TEXT("The dragon's hit reaction loads"), Settings) || !TestNotNull(TEXT("The dragon loads"), DragonClass))
	{
		return false;
	}
	TestTrue(TEXT("The dragon uses it"), GetDefault<ABFBossCharacter>(DragonClass)->HitReaction == Settings);
	FDataValidationContext Good;
	TestEqual(TEXT("Its bones are on the skeleton"), Settings->IsDataValid(Good), EDataValidationResult::Valid);

	const auto RefusedWith = [Settings](TFunctionRef<void(UBFBossHitReactionSettings&)> Break)
	{
		UBFBossHitReactionSettings* Broken = DuplicateObject(Settings, GetTransientPackage());
		Break(*Broken);
		FDataValidationContext Context;
		return Broken->IsDataValid(Context) == EDataValidationResult::Invalid && Context.GetNumErrors() > 0;
	};
	const FName Missing(TEXT("NoSuchBone"));
	TestTrue(TEXT("A missing rotated bone is refused"), RefusedWith([Missing](UBFBossHitReactionSettings& Broken) { Broken.Chains[0].RotatedBones[1] = Missing; }));
	TestTrue(TEXT("A missing end bone is refused"), RefusedWith([Missing](UBFBossHitReactionSettings& Broken) { Broken.Chains[0].EndBone = Missing; }));
	TestTrue(TEXT("A missing hit bone is refused"), RefusedWith([Missing](UBFBossHitReactionSettings& Broken) { Broken.Chains[0].HitBones.Add(Missing); }));
	TestTrue(TEXT("A missing leg bone is refused"), RefusedWith([Missing](UBFBossHitReactionSettings& Broken) { Broken.Legs[0].EndBone = Missing; }));
	TestTrue(TEXT("A missing body bone is refused"), RefusedWith([Missing](UBFBossHitReactionSettings& Broken) { Broken.BodyBone = Missing; }));
	return true;
}

bool FBFDragonHitReactionPartsTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonHitReactionTestData;

	constexpr int32 PartCount = UE_ARRAY_COUNT(Parts);
	constexpr double TableTolerance = 0.2;
	constexpr double PlantedTolerance = 1.0;
	double Light[PartCount] = {};
	double Third[PartCount] = {};
	for (const int32 LightAttack : { 1, 3 })
	{
		FHerd Herd;
		if (!Herd.Spawn(*this, PartCount + 1))
		{
			return false;
		}
		TestEqual(TEXT("Light attack 2 is as heavy as the first, so it moves the parts as far"), Herd.PlayerAttacks[1]->Weight, Herd.PlayerAttacks[0]->Weight);
		Herd.Tick(30);
		FVector Away[PartCount];
		for (int32 Part = 0; Part < PartCount; ++Part)
		{
			Away[Part] = Herd.Hit(Part + 1, Parts[Part], LightAttack);
		}
		TArray<FVector> Shifts[PartCount];
		double FootSlip[PartCount] = {};
		double Stretch = 0.0;
		for (int32 Frame = 0; Frame < 150; ++Frame)
		{
			Herd.Tick();
			for (int32 Part = 0; Part < PartCount; ++Part)
			{
				Shifts[Part].Add(Herd.Shift(Part + 1, Parts[Part].Measured));
				for (const FName LegEnd : LegEnds)
				{
					FootSlip[Part] = FMath::Max(FootSlip[Part], Herd.Shift(Part + 1, LegEnd).Size());
				}
				Stretch = FMath::Max(Stretch, Herd.LegStretch(Part + 1));
			}
		}
		for (int32 Part = 0; Part < PartCount; ++Part)
		{
			int32 PeakFrame = 0;
			double Step = Shifts[Part][0].Size();
			for (int32 Frame = 1; Frame < Shifts[Part].Num(); ++Frame)
			{
				PeakFrame = Shifts[Part][Frame].Size() > Shifts[Part][PeakFrame].Size() ? Frame : PeakFrame;
				Step = FMath::Max(Step, FVector::Dist(Shifts[Part][Frame], Shifts[Part][Frame - 1]));
			}
			const double Peak = Shifts[Part][PeakFrame].Size();
			(LightAttack == 3 ? Third : Light)[Part] = Peak;
			const int32 LastAway = Shifts[Part].FindLastByPredicate([Peak](const FVector& Shift) { return Shift.Size() > Peak * 0.1; });
			const double ReturnSeconds = (LastAway + 2) * TickSeconds;

			const FString Label = FString::Printf(TEXT("%s, light attack %d"), Parts[Part].Name, LightAttack);
			AddInfo(FString::Printf(TEXT("TABLE part|%s|%d|%s|peak_cm=%.1f|peak_s=%.3f|return_s=%.3f|step_cm=%.1f|foot_cm=%.3f"), Parts[Part].Name, LightAttack, *Parts[Part].Measured.ToString(), Peak,
				(PeakFrame + 1) * TickSeconds, ReturnSeconds, Step, FootSlip[Part]));
			const FVector AtPeak = Shifts[Part][PeakFrame];
			TestTrue(FString::Printf(TEXT("%s: the part goes away from the attacker (%s)"), *Label, *AtPeak.ToCompactString()), Peak > 10.0 && (AtPeak.GetSafeNormal2D() | Away[Part]) > 0.5);
			TestTrue(FString::Printf(TEXT("%s: back within a tenth inside one second (%.3f s)"), *Label, ReturnSeconds), ReturnSeconds <= 1.0);
			TestTrue(FString::Printf(TEXT("%s: the legs' ends stay (%.3f cm)"), *Label, FootSlip[Part]), FootSlip[Part] <= PlantedTolerance);
			TestTrue(Label + TEXT(": nothing is left in the end"), Shifts[Part].Last().Size() < 0.5);
			const double Table = LightAttack == 3 ? Parts[Part].Third : Parts[Part].Light;
			if (Table > 0.0)
			{
				TestTrue(FString::Printf(TEXT("%s: %.1f cm is within a fifth of the spec's %.0f cm"), *Label, Peak, Table), FMath::Abs(Peak - Table) <= Table * TableTolerance);
			}
		}
		TestTrue(FString::Printf(TEXT("The legs keep their length (%.4f cm)"), Stretch), Stretch <= BoneLengthTolerance);
	}
	for (int32 Part = 0; Part < PartCount; ++Part)
	{
		TestTrue(FString::Printf(TEXT("%s flinches more from light attack 3 than from 1"), Parts[Part].Name), Third[Part] > Light[Part] * 1.3);
	}
	return true;
}

bool FBFDragonHitReactionStackTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonHitReactionTestData;

	constexpr int32 PartCount = UE_ARRAY_COUNT(Parts);
	double Single[PartCount] = {};
	double SingleStep = 0.0;
	// Frames between the hits: the third alone, the gap that adds up the most, the player's fastest, and the worst of the slower ones.
	for (const int32 Gap : { 0, 6, 32, 48 })
	{
		FHerd Herd;
		if (!Herd.Spawn(*this, PartCount + 1))
		{
			return false;
		}
		Herd.Tick(30);
		double Largest[PartCount] = {};
		double Step[PartCount] = {};
		FVector Previous[PartCount];
		for (FVector& Shift : Previous)
		{
			Shift = FVector::ZeroVector;
		}
		for (int32 Frame = 0; Frame < Gap * 2 + 45; ++Frame)
		{
			for (int32 Part = 0; Part < PartCount; ++Part)
			{
				if (Gap == 0 ? Frame == 0 : Frame % Gap == 0 && Frame / Gap < 3)
				{
					Herd.Hit(Part + 1, Parts[Part], Gap == 0 ? 3 : Frame / Gap + 1);
				}
			}
			Herd.Tick();
			for (int32 Part = 0; Part < PartCount; ++Part)
			{
				const FVector Shift = Herd.Shift(Part + 1, Parts[Part].Measured);
				Largest[Part] = FMath::Max(Largest[Part], Shift.Size());
				Step[Part] = FMath::Max(Step[Part], FVector::Dist(Shift, Previous[Part]));
				Previous[Part] = Shift;
			}
		}
		for (int32 Part = 0; Part < PartCount; ++Part)
		{
			if (Gap == 0)
			{
				Single[Part] = Largest[Part];
				SingleStep = FMath::Max(SingleStep, Step[Part]);
				continue;
			}
			AddInfo(FString::Printf(TEXT("TABLE stack|%s|gap_s=%.2f|cm=%.1f|ratio=%.3f|step_cm=%.1f"), Parts[Part].Name, Gap * TickSeconds, Largest[Part], Largest[Part] / Single[Part], Step[Part]));
			TestTrue(FString::Printf(TEXT("%s: three light attacks %.2f s apart move it %.3f times as far as the third alone"), Parts[Part].Name, Gap * TickSeconds, Largest[Part] / Single[Part]),
				Largest[Part] <= Single[Part] * 1.3);
		}
	}

	// Two parts, a tenth of a second apart.
	FHerd Herd;
	if (!Herd.Spawn(*this, PartCount + 1))
	{
		return false;
	}
	Herd.Tick(30);
	for (int32 Part = 0; Part < PartCount; ++Part)
	{
		Herd.Hit(Part + 1, Parts[Part], 3);
	}
	double Largest = 0.0;
	TArray<FVector> Previous;
	Previous.Init(FVector::ZeroVector, PartCount * PartCount);
	for (int32 Frame = 0; Frame < 60; ++Frame)
	{
		if (Frame == 6)
		{
			for (int32 Part = 0; Part < PartCount; ++Part)
			{
				Herd.Hit(Part + 1, Parts[(Part + 1) % PartCount], 3);
			}
		}
		Herd.Tick();
		for (int32 Part = 0; Part < PartCount; ++Part)
		{
			for (int32 Bone = 0; Bone < PartCount; ++Bone)
			{
				FVector& Last = Previous[Part * PartCount + Bone];
				const FVector Shift = Herd.Shift(Part + 1, Parts[Bone].Measured);
				Largest = FMath::Max(Largest, FVector::Dist(Shift, Last));
				Last = Shift;
			}
		}
	}
	AddInfo(FString::Printf(TEXT("TABLE two_parts|step_cm=%.1f|single_step_cm=%.1f"), Largest, SingleStep));
	TestTrue(FString::Printf(TEXT("Two parts in a row move a bone by %.1f cm in one frame, no more than twice the %.1f cm of one hit"), Largest, SingleStep), Largest <= SingleStep * 2.0);
	return true;
}

bool FBFDragonHitReactionAttackTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonHitReactionTestData;

	constexpr int32 PartCount = UE_ARRAY_COUNT(Parts);
	constexpr double ShapeTolerance = 10.0;
	constexpr double FireAngleTolerance = 1.0;
	constexpr double PlantedTolerance = 1.0;
	// A leg end that the clip moves less than this in a frame stands on the ground.
	constexpr double PlantedMove = 1.0;
	// The largest moves in one frame are 40.4 cm for a leg, with the roar, and 55.9 cm for the tail, with the fireballs. A knee that
	// snaps over moves 71 cm.
	constexpr double LegStepTolerance = 45.0;
	constexpr double StepTolerance = 60.0;
	for (const FAttackRun& Run : LoadAttackRuns(*this))
	{
		const TCHAR* const Name = *Run.Name;
		const UBFBossAttackDefinition* const Attack = Run.Attack;
		struct FCheck
		{
			FFloatInterval Seconds;
			TArray<FBFBoneSweepShape> Shapes;
			const UBFBossProjectileDefinition* Projectile = nullptr;
		};
		TArray<FCheck> Checks;
		TArray<FFloatInterval> HitWindows;
		for (const FAnimNotifyEvent& Notify : Attack->Montage->Notifies)
		{
			const FFloatInterval Seconds(Notify.GetTriggerTime(), Notify.GetEndTriggerTime());
			const UBFAnimNotifyState_BossProjectile* Stream = Cast<UBFAnimNotifyState_BossProjectile>(Notify.NotifyStateClass);
			const UBFAnimNotify_BossProjectile* Shot = Cast<UBFAnimNotify_BossProjectile>(Notify.Notify);
			if (Stream || Shot)
			{
				Checks.Add({ Seconds, {}, Stream ? Stream->Projectile : Shot->Projectile });
			}
			else if (Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<UBFAnimNotifyState_HitWindow>())
			{
				HitWindows.Add(Seconds);
			}
		}
		HitWindows.Sort([](const FFloatInterval& A, const FFloatInterval& B) { return A.Min < B.Min; });
		for (int32 Index = 0; Index < HitWindows.Num(); ++Index)
		{
			Checks.Add({ HitWindows[Index], TArray<FBFBoneSweepShape>(BFBoneSweepRules::SelectWindowShapes(Attack->Shapes, Attack->WindowShapes, Index)) });
		}
		if (Run.bTakeLink)
		{
			const FFloatInterval Skipped = GetSkipped(*Attack);
			Checks.RemoveAll([&Skipped](const FCheck& Check) { return Skipped.Contains(Check.Seconds.Min); });
		}
		Checks.Sort([](const FCheck& A, const FCheck& B) { return A.Seconds.Min < B.Seconds.Min; });
		TestTrue(FString::Printf(TEXT("%s can hit"), Name), Checks.Num() > 0);
		// The parts are held still only while the montage is active, which ends when it blends out.
		const double BlendOutStart = Attack->Montage->GetPlayLength() - Attack->Montage->BlendOut.GetBlendTime() * Attack->PlayRate * Attack->Montage->RateScale;
		double LastWindowEnd = 0.0;
		for (const FCheck& Check : Checks)
		{
			LastWindowEnd = FMath::Max<double>(LastWindowEnd, Check.Seconds.Max);
		}
		AddInfo(FString::Printf(TEXT("TABLE blend_out|%s|last_window_s=%.3f|blend_out_s=%.3f"), Name, LastWindowEnd, BlendOutStart));
		TestTrue(FString::Printf(TEXT("%s: the last window ends at %.3f s, before the blend out at %.3f s"), Name, LastWindowEnd, BlendOutStart), LastWindowEnd < BlendOutStart);

		// Every part is hit once before each window, so that the flinch returns or still grows when the window opens, and once inside the
		// window. Of seven moments from 0.35 s before the opening to 0.3 s after it, the first shows a knee that snaps over best (71 cm in
		// one frame), and the second gives a leg its largest step.
		constexpr double SecondsAfterLastWindow = 0.7;
		double ShapeError[PartCount] = {};
		double FireError[PartCount] = {};
		double FireAngle[PartCount] = {};
		double FootSlip = 0.0;
		double LiftedSlip = 0.0;
		double Stretch = 0.0;
		double Step[PartCount] = {};
		double FlinchOutside = 0.0;
		bool bSameMontage = true;
		for (const float Lead : { 0.35f, 0.12f, -0.1f })
		{
			FHerd Herd;
			Herd.bPoseOnly = true;
			if (!Herd.Spawn(*this, PartCount + 1) || !Herd.StartAttack(*this, *Attack, Run.bTakeLink))
			{
				return false;
			}
			TArray<bool> bHitDone;
			bHitDone.Init(false, Checks.Num());
			double Last = 0.0;
			double LastHit = -1.0;
			FVector LastShifts[PartCount];
			for (FVector& Shift : LastShifts)
			{
				Shift = FVector::ZeroVector;
			}
			FVector LastEnds[UE_ARRAY_COUNT(LegEnds)];
			for (int32 Leg = 0; Leg < UE_ARRAY_COUNT(LegEnds); ++Leg)
			{
				LastEnds[Leg] = Herd.Dragons[0]->GetMesh()->GetBoneLocation(LegEnds[Leg]);
			}
			for (int32 Frame = 0; Frame < 1200; ++Frame)
			{
				const double Position = FHerd::Anim(Herd.Dragons[0])->Montage_GetPosition(Attack->Montage);
				if ((!FHerd::Anim(Herd.Dragons[0])->Montage_IsActive(Attack->Montage) && Frame > 1) || Position > LastWindowEnd + SecondsAfterLastWindow)
				{
					break;
				}
				for (int32 Check = 0; Check < Checks.Num(); ++Check)
				{
					if (!bHitDone[Check] && Position >= Checks[Check].Seconds.Min - Lead)
					{
						bHitDone[Check] = true;
						// The windows of a fast sequence get one hit between them, as a sword gives.
						if (Position - LastHit < 0.4 && LastHit >= 0.0)
						{
							continue;
						}
						LastHit = Position;
						for (int32 Part = 0; Part < PartCount; ++Part)
						{
							Herd.Hit(Part + 1, Parts[Part], 3);
						}
					}
				}
				Herd.Tick();
				const double Now = FHerd::Anim(Herd.Dragons[0])->Montage_GetPosition(Attack->Montage);
				FVector Ends[UE_ARRAY_COUNT(LegEnds)];
				for (int32 Leg = 0; Leg < UE_ARRAY_COUNT(LegEnds); ++Leg)
				{
					Ends[Leg] = Herd.Dragons[0]->GetMesh()->GetBoneLocation(LegEnds[Leg]);
				}
				for (int32 Part = 0; Part < PartCount; ++Part)
				{
					bSameMontage &= FMath::IsNearlyEqual(FHerd::Anim(Herd.Dragons[Part + 1])->Montage_GetPosition(Attack->Montage), Now, 1.e-4);
					const FVector Shift = Herd.Shift(Part + 1, Parts[Part].Measured);
					FlinchOutside = FMath::Max(FlinchOutside, Shift.Size());
					Step[Part] = FMath::Max(Step[Part], FVector::Dist(Shift, LastShifts[Part]));
					Stretch = FMath::Max(Stretch, Herd.LegStretch(Part + 1));
					LastShifts[Part] = Shift;
					for (int32 Leg = 0; Leg < UE_ARRAY_COUNT(LegEnds); ++Leg)
					{
						const double Slip = Herd.Shift(Part + 1, LegEnds[Leg]).Size();
						double& Largest = FVector::Dist(Ends[Leg], LastEnds[Leg]) < PlantedMove ? FootSlip : LiftedSlip;
						Largest = FMath::Max(Largest, Slip);
					}
				}
				FMemory::Memcpy(LastEnds, Ends, sizeof(Ends));
				for (const FCheck& Check : Checks)
				{
					// The frame that passes a shot without a length sends it.
					if (Now < Check.Seconds.Min || Last > Check.Seconds.Max)
					{
						continue;
					}
					for (int32 Part = 0; Part < PartCount; ++Part)
					{
						const auto PlaceError = [&Herd, Part](FName Bone, const FVector& Offset)
						{
							return FVector::Dist(Herd.Bone(Part + 1, Bone).TransformPosition(Offset), Herd.Bone(0, Bone).TransformPosition(Offset));
						};
						for (const FBFBoneSweepShape& Shape : Check.Shapes)
						{
							ShapeError[Part] = FMath::Max(ShapeError[Part], PlaceError(Shape.Bone, Shape.Offset));
							if (Shape.IsCapsule())
							{
								ShapeError[Part] = FMath::Max(ShapeError[Part], PlaceError(Shape.EndBone, Shape.EndOffset));
							}
						}
						if (Check.Projectile)
						{
							FireError[Part] = FMath::Max(FireError[Part], PlaceError(Check.Projectile->SpawnBone, Check.Projectile->SpawnOffset));
							const FQuat Turn = Herd.Bone(Part + 1, Check.Projectile->SpawnBone).GetRotation() * Herd.Bone(0, Check.Projectile->SpawnBone).GetRotation().Inverse();
							FireAngle[Part] = FMath::Max(FireAngle[Part], FMath::RadiansToDegrees(Turn.GetNormalized().GetAngle()));
							for (const FName Jaw : { Check.Projectile->Mouth.UpperJawBone, Check.Projectile->Mouth.LowerJawBone })
							{
								if (Check.Projectile->Mouth.IsSet())
								{
									const FQuat JawTurn = Herd.Bone(Part + 1, Jaw).GetRotation() * Herd.Bone(0, Jaw).GetRotation().Inverse();
									FireAngle[Part] = FMath::Max(FireAngle[Part], FMath::RadiansToDegrees(JawTurn.GetNormalized().GetAngle()));
								}
							}
						}
					}
				}
				Last = Now;
			}
			TestFalse(FString::Printf(TEXT("%s reaches every window"), Name), bHitDone.Contains(false));
		}
		for (int32 Part = 0; Part < PartCount; ++Part)
		{
			AddInfo(FString::Printf(TEXT("TABLE attack|%s|%s|shape_cm=%.2f|fire_cm=%.2f|fire_deg=%.3f|step_cm=%.1f"), Name, Parts[Part].Name, ShapeError[Part], FireError[Part], FireAngle[Part], Step[Part]));
			const FString Label = FString::Printf(TEXT("%s, hit on the %s"), Name, Parts[Part].Name);
			const bool bLeg = FCString::Stristr(Parts[Part].Name, TEXT("leg")) != nullptr;
			TestTrue(FString::Printf(TEXT("%s: the part does not jump (%.1f cm in one frame)"), *Label, Step[Part]), Step[Part] <= (bLeg ? LegStepTolerance : StepTolerance));
			TestTrue(FString::Printf(TEXT("%s: the hit shapes stay with the clip (%.2f cm)"), *Label, ShapeError[Part]), ShapeError[Part] <= ShapeTolerance);
			TestTrue(FString::Printf(TEXT("%s: the fire leaves from the same place (%.2f cm)"), *Label, FireError[Part]), FireError[Part] <= ShapeTolerance);
			TestTrue(FString::Printf(TEXT("%s: the fire leaves in the same direction (%.3f degrees)"), *Label, FireAngle[Part]), FireAngle[Part] <= FireAngleTolerance);
		}
		AddInfo(FString::Printf(TEXT("TABLE attack_all|%s|foot_cm=%.3f|lifted_cm=%.1f|flinch_cm=%.1f|stretch_cm=%.4f|same_montage=%d"), Name, FootSlip, LiftedSlip, FlinchOutside, Stretch, bSameMontage ? 1 : 0));
		TestTrue(FString::Printf(TEXT("%s: the planted feet stay with the clip (%.3f cm)"), Name, FootSlip), FootSlip <= PlantedTolerance);
		TestTrue(FString::Printf(TEXT("%s: the legs keep their length (%.4f cm)"), Name, Stretch), Stretch <= BoneLengthTolerance);
		TestTrue(FString::Printf(TEXT("%s: the parts still flinch around the windows (%.1f cm)"), Name, FlinchOutside), FlinchOutside > 20.0);
		TestTrue(FString::Printf(TEXT("%s: the hits do not hold the attack up"), Name), bSameMontage);
	}
	return true;
}

bool FBFDragonHitReactionKneesTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonHitReactionTestData;

	constexpr int32 PartCount = UE_ARRAY_COUNT(Parts);
	constexpr int32 LegCount = UE_ARRAY_COUNT(LegEnds);
	// One dragon more takes its hits in turn on the belly and the legs, which adds their sags up.
	constexpr int32 BellyPart = 3;
	constexpr int32 MixedParts[] = { BellyPart, 1, 4, BellyPart, 2, 5 };
	constexpr int32 StruckCount = PartCount + 1;
	constexpr int32 LongestFrames = 1200;
	constexpr int32 IdleFrames = 600;
	// The player's fastest gap. The first hits come at different frames, so that the body is at its lowest all over the clip.
	constexpr int32 FramesBetweenHits = 32;
	constexpr int32 PhaseFrames = 8;
	constexpr int32 PhaseCount = FramesBetweenHits / PhaseFrames;
	// KneeAim needs a clip whose joints never bend backward: the knee would snap over as the body sinks. A straight leg is at 0.
	constexpr double BackwardTolerance = 0.1;
	// The largest are 49.5 cm across, on the left hind leg of the roar, whose thigh turns in the clip, and 27.7 cm more than the clip
	// moves the knee, where a hit on the belly opens a foreleg of the fireballs.
	constexpr double SwingTolerance = 55.0;
	constexpr double ExcessTolerance = 30.0;
	constexpr double FootTolerance = 1.0;

	const UBFBossHitReactionSettings* Settings = LoadObject<UBFBossHitReactionSettings>(nullptr, SettingsPath);
	if (!TestNotNull(TEXT("The dragon's hit reaction loads"), Settings) || !TestEqual(TEXT("It has every leg"), Settings->Legs.Num(), LegCount))
	{
		return false;
	}

	struct FKnee
	{
		FVector Place;
		// Off the line from the hip to the foot: along the side the joint bends to, and across it.
		FVector2D Bend;
	};
	struct FWorst
	{
		double Amount = 0.0;
		FString Note;

		void Take(double Other, TFunctionRef<FString()> Describe)
		{
			if (Other > Amount)
			{
				Amount = Other;
				Note = Describe();
			}
		}
	};
	const auto Run = [&](const TCHAR* Name, TFunctionRef<bool(FHerd&)> Start, const UAnimMontage* Montage)
	{
		double LeastClipSide[LegCount];
		double LeastClipAt[LegCount] = {};
		double LeastStruckSide[LegCount];
		FWorst Swing[LegCount];
		FWorst Step[LegCount];
		FWorst Excess[LegCount];
		FWorst FootSlip[LegCount];
		double BellyShift = 0.0;
		double BellyStep = 0.0;
		for (int32 Leg = 0; Leg < LegCount; ++Leg)
		{
			LeastClipSide[Leg] = UE_BIG_NUMBER;
			LeastStruckSide[Leg] = UE_BIG_NUMBER;
		}
		FHerd Herd;
		Herd.bPoseOnly = true;
		if (!Herd.Spawn(*this, StruckCount * PhaseCount + 1) || !Start(Herd))
		{
			return false;
		}
		FBFBossHitReaction Reaction;
		FBFBossHitReactionPose Pose;
		Reaction.Configure(*Settings, *Herd.Dragons[0]->GetMesh()->GetSkeletalMeshAsset());
		Reaction.AddHit({ TEXT("Head"), EBFAttackWeight::Medium, FVector::ZeroVector, FVector(100.0, 0.0, 0.0), FVector::BackwardVector });
		Reaction.Update(TickSeconds, {}, Pose);

		const auto Read = [&](int32 Dragon, int32 Leg)
		{
			const FBFBossHitReactionLeg& Bones = Settings->Legs[Leg];
			const FTransform ClipUpper = Herd.Bone(0, Bones.UpperBone);
			const FVector ClipLine = (Herd.Bone(0, Bones.EndBone).GetLocation() - ClipUpper.GetLocation()).GetSafeNormal();
			const FVector ClipSide = FVector::VectorPlaneProject(ClipUpper.TransformVectorNoScale(Pose.Legs[Leg].BendSide), ClipLine).GetSafeNormal();
			const FVector Hip = Herd.Bone(Dragon, Bones.UpperBone).GetLocation();
			const FVector Line = (Herd.Bone(Dragon, Bones.EndBone).GetLocation() - Hip).GetSafeNormal();
			const FVector Side = FQuat::FindBetweenNormals(ClipLine, Line).RotateVector(ClipSide);
			const FVector Knee = Herd.Bone(Dragon, Bones.MiddleBone).GetLocation();
			return FKnee{ Knee, FVector2D((Knee - Hip) | Side, (Knee - Hip) | (Line ^ Side)) };
		};
		FKnee Last[StruckCount * PhaseCount + 1][LegCount];
		FVector LastBelly[PhaseCount];
		for (FVector& Shift : LastBelly)
		{
			Shift = FVector::ZeroVector;
		}
		const int32 Frames = Montage ? LongestFrames : IdleFrames;
		for (int32 Frame = 0; Frame < Frames && (!Montage || Frame < 2 || FHerd::Anim(Herd.Dragons[0])->Montage_IsPlaying(Montage)); ++Frame)
		{
			if (Frame > 0 && Frame % PhaseFrames == 0)
			{
				const int32 First = Frame % FramesBetweenHits / PhaseFrames * StruckCount + 1;
				for (int32 Part = 0; Part < PartCount; ++Part)
				{
					Herd.Hit(First + Part, Parts[Part], 3);
				}
				Herd.Hit(First + PartCount, Parts[MixedParts[Frame / FramesBetweenHits % UE_ARRAY_COUNT(MixedParts)]], 3);
			}
			Herd.Tick();
			const double Position = Montage ? FHerd::Anim(Herd.Dragons[0])->Montage_GetPosition(Montage) : Frame * TickSeconds;
			for (int32 Phase = 0; Phase < PhaseCount; ++Phase)
			{
				const FVector Belly = Herd.Shift(Phase * StruckCount + BellyPart + 1, Parts[BellyPart].Measured);
				BellyShift = FMath::Max(BellyShift, Belly.Size());
				BellyStep = FMath::Max(BellyStep, FVector::Dist(Belly, LastBelly[Phase]));
				LastBelly[Phase] = Belly;
			}
			for (int32 Leg = 0; Leg < LegCount; ++Leg)
			{
				const FKnee Clip = Read(0, Leg);
				if (Clip.Bend.X < LeastClipSide[Leg])
				{
					LeastClipSide[Leg] = Clip.Bend.X;
					LeastClipAt[Leg] = Position;
				}
				const FKnee LastClip = Last[0][Leg];
				Last[0][Leg] = Clip;
				for (int32 Dragon = 1; Dragon < Herd.Dragons.Num(); ++Dragon)
				{
					const FKnee Struck = Read(Dragon, Leg);
					const FKnee LastStruck = Last[Dragon][Leg];
					Last[Dragon][Leg] = Struck;
					LeastStruckSide[Leg] = FMath::Min(LeastStruckSide[Leg], Struck.Bend.X);
					if (Frame == 0)
					{
						continue;
					}
					const double ClipMove = FVector::Dist(Clip.Place, LastClip.Place);
					const double StruckMove = FVector::Dist(Struck.Place, LastStruck.Place);
					const auto Describe = [&]()
					{
						const int32 Phase = (Dragon - 1) / StruckCount * PhaseFrames;
						const int32 Part = (Dragon - 1) % StruckCount;
						return FString::Printf(TEXT("%s at %.3f s, knee %.1f, clip %.1f, bend %.1f to %.1f, first hit in frame %d"), Part == PartCount ? TEXT("Belly and legs") : Parts[Part].Name, Position, StruckMove, ClipMove,
							LastStruck.Bend.Size(), Struck.Bend.Size(), Phase > 0 ? Phase : FramesBetweenHits);
					};
					FootSlip[Leg].Take(Herd.Shift(Dragon, Settings->Legs[Leg].EndBone).Size(), Describe);
					Step[Leg].Take(FVector::Dist(Struck.Place - Clip.Place, LastStruck.Place - LastClip.Place), Describe);
					Excess[Leg].Take(StruckMove - ClipMove, Describe);
					Swing[Leg].Take(FVector2D::Distance(Struck.Bend.GetSafeNormal(), LastStruck.Bend.GetSafeNormal()) * FMath::Min(Struck.Bend.Size(), LastStruck.Bend.Size()), Describe);
				}
			}
		}
		AddInfo(FString::Printf(TEXT("TABLE belly|%s|cm=%.1f|step_cm=%.1f"), Name, BellyShift, BellyStep));
		for (int32 Leg = 0; Leg < LegCount; ++Leg)
		{
			const FString Knee = Settings->Legs[Leg].MiddleBone.ToString();
			AddInfo(FString::Printf(TEXT("TABLE knee|%s|%s|clip_side_cm=%.2f|clip_side_s=%.3f|struck_side_cm=%.2f|step_cm=%.1f|%s|excess_cm=%.1f|%s|swing_cm=%.1f|%s|foot_cm=%.2f"), Name, *Knee, LeastClipSide[Leg], LeastClipAt[Leg],
				LeastStruckSide[Leg], Step[Leg].Amount, *Step[Leg].Note, Excess[Leg].Amount, *Excess[Leg].Note, Swing[Leg].Amount, *Swing[Leg].Note, FootSlip[Leg].Amount));
			const FString Label = FString::Printf(TEXT("%s, %s"), Name, *Knee);
			TestTrue(FString::Printf(TEXT("%s: the clip does not bend the joint backward (%.2f cm at %.3f s)"), *Label, LeastClipSide[Leg], LeastClipAt[Leg]), LeastClipSide[Leg] >= -BackwardTolerance);
			TestTrue(FString::Printf(TEXT("%s: a hit does not bend the joint backward (%.2f cm)"), *Label, LeastStruckSide[Leg]), LeastStruckSide[Leg] >= -BackwardTolerance);
			TestTrue(FString::Printf(TEXT("%s: the knee does not snap over (%.1f cm in one frame, %s)"), *Label, Swing[Leg].Amount, *Swing[Leg].Note), Swing[Leg].Amount <= SwingTolerance);
			TestTrue(FString::Printf(TEXT("%s: the knee does not jump off the clip (%.1f cm in one frame, %s)"), *Label, Excess[Leg].Amount, *Excess[Leg].Note), Excess[Leg].Amount <= ExcessTolerance);
			TestTrue(FString::Printf(TEXT("%s: the leg's end stays (%.2f cm, %s)"), *Label, FootSlip[Leg].Amount, *FootSlip[Leg].Note), FootSlip[Leg].Amount <= FootTolerance);
		}
		return true;
	};

	if (!Run(TEXT("Idle"), [](FHerd&) { return true; }, nullptr))
	{
		return false;
	}
	for (const TCHAR* const Name : { TEXT("Walk"), TEXT("Turn45L"), TEXT("Turn45R"), TEXT("Turn90L"), TEXT("Turn90R") })
	{
		UAnimMontage* Montage = LoadObject<UAnimMontage>(nullptr, *FString::Format(MontagePath, { Name }));
		if (!TestNotNull(FString::Printf(TEXT("%s loads"), Name), Montage) || !Run(Name, [Montage](FHerd& Herd)
		{
			for (const ABFBossCharacter* Dragon : Herd.Dragons)
			{
				FHerd::Anim(Dragon)->Montage_Play(Montage);
			}
			return true;
		}, Montage))
		{
			return false;
		}
	}
	for (const FAttackRun& Attack : LoadAttackRuns(*this))
	{
		if (!Run(*Attack.Name, [this, &Attack](FHerd& Herd) { return Herd.StartAttack(*this, *Attack.Attack, Attack.bTakeLink); }, Attack.Attack->Montage))
		{
			return false;
		}
	}
	return true;
}

bool FBFDragonHitReactionSweepTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonHitReactionTestData;

	constexpr int32 PartCount = UE_ARRAY_COUNT(Parts);
	// The spec allows 10 cm. A flinch that ends as the window opens, not a frame before, already stays under that: it is 2.3 cm off.
	constexpr double SweepTolerance = 0.5;
	// The flinch is near its largest when the window opens.
	constexpr double Lead = 0.2;
	constexpr double SecondsBetweenHits = 0.4;
	// At 60 a flinch that ends as the window opens is off by less than the tolerance.
	constexpr int32 FramesPerSecond = 30;
	const auto SweepsOf = [](const FHerd& Herd, int32 Index) { return Herd.Dragons[Index]->FindComponentByClass<UBFHitSweepComponent>(); };
	for (const FAttackRun& Run : LoadAttackRuns(*this))
	{
		const TCHAR* const Name = *Run.Name;
		const UBFBossAttackDefinition* const Attack = Run.Attack;
		TArray<FFloatInterval> HitWindows;
		for (const FAnimNotifyEvent& Notify : Attack->Montage->Notifies)
		{
			if (Notify.NotifyStateClass && Notify.NotifyStateClass->IsA<UBFAnimNotifyState_HitWindow>())
			{
				HitWindows.Emplace(Notify.GetTriggerTime(), Notify.GetEndTriggerTime());
			}
		}
		if (HitWindows.IsEmpty())
		{
			continue;
		}
		HitWindows.Sort([](const FFloatInterval& A, const FFloatInterval& B) { return A.Min < B.Min; });
		FHerd Herd;
		if (!Herd.Spawn(*this, PartCount + 1))
		{
			return false;
		}
		Herd.FrameSeconds = 1.f / FramesPerSecond;
		if (!Herd.StartAttack(*this, *Attack, Run.bTakeLink))
		{
			return false;
		}
		double Error = 0.0;
		double Flinch = 0.0;
		double LastHit = -SecondsBetweenHits;
		int32 NextHit = 0;
		int32 WaveSweeps = 0;
		bool bSameSweeps = true;
		const int32 FirstSerial = SweepsOf(Herd, 0)->GetHitWindowSerial();
		for (int32 Frame = 0; Frame < 20 * FramesPerSecond; ++Frame)
		{
			const UBFBossAnimInstance* Still = FHerd::Anim(Herd.Dragons[0]);
			const double Position = Still->Montage_GetPosition(Attack->Montage);
			if ((!Still->Montage_IsActive(Attack->Montage) && Frame > 1) || Position > HitWindows.Last().Max)
			{
				break;
			}
			if (HitWindows.IsValidIndex(NextHit) && Position >= HitWindows[NextHit].Min - Lead)
			{
				++NextHit;
				for (int32 Part = 0; Part < PartCount && Position - LastHit >= SecondsBetweenHits; ++Part)
				{
					Herd.Hit(Part + 1, Parts[Part], 3);
				}
				LastHit = Position - LastHit >= SecondsBetweenHits ? Position : LastHit;
			}
			for (int32 Part = 0; Part < PartCount; ++Part)
			{
				Flinch = FMath::Max(Flinch, Herd.Shift(Part + 1, Parts[Part].Measured).Size());
			}
			Herd.Tick();
			const TConstArrayView<FBFHitSweepRecord> Clip = SweepsOf(Herd, 0)->GetLastHitWindowSweeps();
			for (int32 Index = 0; Index < Clip.Num(); ++Index)
			{
				if (Clip[Index].Frame != static_cast<int64>(GFrameCounter))
				{
					continue;
				}
				WaveSweeps += Attack->Shockwave.IsSet() && Clip[Index].Radius == Attack->Shockwave.Radius ? 1 : 0;
				for (int32 Part = 0; Part < PartCount; ++Part)
				{
					const TConstArrayView<FBFHitSweepRecord> Struck = SweepsOf(Herd, Part + 1)->GetLastHitWindowSweeps();
					const FVector Apart(0.0, (Part + 1) * DragonSpacing, 0.0);
					if (!Struck.IsValidIndex(Index) || Struck[Index].Radius != Clip[Index].Radius || !FMath::IsNearlyEqual(Struck[Index].StartPosition, Clip[Index].StartPosition, 1.e-4f))
					{
						bSameSweeps = false;
						continue;
					}
					Error = FMath::Max3(Error, FVector::Dist(Struck[Index].Start - Apart, Clip[Index].Start), FVector::Dist(Struck[Index].End - Apart, Clip[Index].End));
				}
			}
		}
		const int32 Windows = SweepsOf(Herd, 0)->GetHitWindowSerial() - FirstSerial;
		AddInfo(FString::Printf(TEXT("TABLE sweep|%s|windows=%d|sweep_cm=%.3f|flinch_cm=%.1f|wave_sweeps=%d"), Name, Windows, Error, Flinch, WaveSweeps));
		TestEqual(FString::Printf(TEXT("%s sweeps in every window"), Name), Windows, HitWindows.Num());
		TestTrue(FString::Printf(TEXT("%s sweeps its shockwave"), Name), !Attack->Shockwave.IsSet() || WaveSweeps > 0);
		TestTrue(FString::Printf(TEXT("%s: the parts flinch (%.1f cm)"), Name, Flinch), Flinch > 20.0);
		TestTrue(FString::Printf(TEXT("%s: a struck dragon sweeps at the same moments"), Name), bSameSweeps);
		TestTrue(FString::Printf(TEXT("%s: the sweeps go where the clip has them (%.2f cm)"), Name, Error), Error <= SweepTolerance);
	}
	return true;
}

bool FBFDragonHitReactionLinkTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonHitReactionTestData;

	constexpr double Lead = 0.15;
	const FPart& Head = Parts[0];
	const UBFBossAttackDefinition* Attack = LoadBossAttack(TEXT("RearingFireballs"));
	if (!TestNotNull(TEXT("The fireballs load"), Attack))
	{
		return false;
	}
	const FFloatInterval Skipped = GetSkipped(*Attack);
	for (const bool bTakeLink : { false, true })
	{
		const TCHAR* const Label = bTakeLink ? TEXT("With the link") : TEXT("Without the link");
		FHerd Herd;
		if (!Herd.Spawn(*this, 2) || !Herd.StartAttack(*this, *Attack, bTakeLink))
		{
			return false;
		}
		const auto Position = [&Herd, Attack]() { return FHerd::Anim(Herd.Dragons[0])->Montage_GetPosition(Attack->Montage); };
		int32 Frame = 0;
		for (; Frame < 1200 && Position() < Skipped.Min - Lead; ++Frame)
		{
			Herd.Tick();
		}
		Herd.Hit(1, Head, 3);
		FVector Before = FVector::ZeroVector;
		for (; Frame < 1200 && Position() < Skipped.Min; ++Frame)
		{
			Before = Herd.Shift(1, Head.Measured);
			Herd.Tick();
		}
		const FVector After = Herd.Shift(1, Head.Measured);
		AddInfo(FString::Printf(TEXT("TABLE link|%s|position=%.3f|before_cm=%.1f|after_cm=%.1f|step_cm=%.1f"), Label, Position(), Before.Size(), After.Size(), FVector::Dist(Before, After)));
		TestEqual(FString::Printf(TEXT("%s: the montage skips the last loop"), Label), Position() >= Skipped.Max, bTakeLink);
		TestTrue(FString::Printf(TEXT("%s: the head is away before the section ends (%.1f cm)"), Label, Before.Size()), Before.Size() > 50.0);
		TestTrue(FString::Printf(TEXT("%s: the flinch goes on into the next section (%.1f cm, then %.1f cm)"), Label, Before.Size(), After.Size()), After.Size() > Before.Size() * 0.7);
	}

	// A shot that the montage still plays in the frame in which it takes the link holds the head still.
	FBFBossHitReaction Reaction;
	const UBFBossHitReactionSettings* Settings = LoadObject<UBFBossHitReactionSettings>(nullptr, SettingsPath);
	const USkeletalMesh* Mesh = GetDefault<ABFBossCharacter>(LoadClass<ABFBossCharacter>(nullptr, DragonClassPath))->GetMesh()->GetSkeletalMeshAsset();
	if (!TestNotNull(TEXT("The dragon's hit reaction loads"), Settings) || !TestNotNull(TEXT("The dragon has a mesh"), Mesh))
	{
		return false;
	}
	Reaction.Configure(*Settings, *Mesh);
	Reaction.SetAttack(*Attack);
	const FBFBossHitReactionWindow* Shot = Reaction.GetWindows().FindByPredicate([&Skipped](const FBFBossHitReactionWindow& Window) { return Window.Seconds.Max < Skipped.Min; });
	if (!TestNotNull(TEXT("There is a shot before the link"), Shot))
	{
		return false;
	}
	const FFloatInterval AroundShot(Shot->Seconds.Min - 0.01f, Shot->Seconds.Min + 0.005f);
	const auto PushAfterJump = [&](const TOptional<FFloatInterval>& BeforeJump)
	{
		FBFBossHitReactionPose Pose;
		Reaction.AddHit({ TEXT("Head"), EBFAttackWeight::Medium, FVector::ZeroVector, FVector(100.0, 0.0, 0.0), FVector::BackwardVector });
		Reaction.Update(TickSeconds, FBFBossHitReactionMoment{ Skipped.Max, Skipped.Max + 0.005, BeforeJump, TickSeconds, 1.0 }, Pose);
		return Pose.Bends.IsEmpty() ? -1.0 : Pose.Bends[0].Push.Size();
	};
	TestTrue(TEXT("The head flinches after a jump that played no shot"), PushAfterJump({}) > 1.0);
	TestEqual(TEXT("The head is still when the frame played a shot before its jump"), PushAfterJump(AroundShot), 0.0);
	return true;
}

bool FBFDragonHitReactionGazeTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonHitReactionTestData;

	// The gaze follows the target while the breath winds up.
	const UBFBossAttackDefinition* Breath = LoadBossAttack(TEXT("LineBreath"));
	FHerd Herd;
	if (!TestNotNull(TEXT("The breath loads"), Breath) || !Herd.Spawn(*this, 2))
	{
		return false;
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Herd.Players[Index]->SetActorLocation(Herd.Dragons[Index]->GetActorLocation() + FVector(1500.0, 500.0, 0.0));
		TestTrue(TEXT("The breath starts"), Herd.Dragons[Index]->GetCombat()->StartAttack(Herd.Players[Index], Breath));
	}
	Herd.Tick(20);
	Herd.Hit(1, Parts[0], 3);
	double Flinch = 0.0;
	double GazeError = 0.0;
	double PointError = 0.0;
	double TurnedYaw = 0.0;
	for (int32 Frame = 0; Frame < 40; ++Frame)
	{
		Herd.Tick();
		const UBFBossAnimInstance* Still = FHerd::Anim(Herd.Dragons[0]);
		const UBFBossAnimInstance* Struck = FHerd::Anim(Herd.Dragons[1]);
		Flinch = FMath::Max(Flinch, Herd.Shift(1, TEXT("Head")).Size());
		GazeError = FMath::Max3<double>(GazeError, FMath::Abs(Still->LookAtYaw - Struck->LookAtYaw), FMath::Abs(Still->LookAtPitch - Struck->LookAtPitch));
		TurnedYaw = FMath::Max(TurnedYaw, FMath::Abs(Still->LookAtYaw));
		for (const FBFLockOnPoint& Point : Herd.Dragons[0]->GetLockOnPoints())
		{
			const FVector StillPoint = BFLockOnTargeting::GetPointLocation(*Herd.Dragons[0], Point.BoneName) - Herd.Dragons[0]->GetActorLocation();
			const FVector StruckPoint = BFLockOnTargeting::GetPointLocation(*Herd.Dragons[1], Point.BoneName) - Herd.Dragons[1]->GetActorLocation();
			PointError = FMath::Max(PointError, FVector::Dist(StillPoint, StruckPoint));
		}
	}
	AddInfo(FString::Printf(TEXT("TABLE gaze|flinch_cm=%.1f|gaze_deg=%.4f|lock_on_cm=%.4f|turned_deg=%.1f"), Flinch, GazeError, PointError, TurnedYaw));
	TestTrue(FString::Printf(TEXT("The head flinches (%.1f cm)"), Flinch), Flinch > 20.0);
	TestTrue(FString::Printf(TEXT("The gaze turns toward the target (%.1f degrees)"), TurnedYaw), TurnedYaw > 1.0);
	TestTrue(FString::Printf(TEXT("The gaze does not follow the flinch (%.4f degrees)"), GazeError), GazeError < 0.05);
	TestTrue(FString::Printf(TEXT("The lock-on points do not follow the flinch (%.4f cm)"), PointError), PointError < 0.5);
	return true;
}

bool FBFDragonHitReactionPushTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonHitReactionTestData;

	constexpr double PushTolerance = 5.0;
	constexpr double WalkFrom = 300.0;
	constexpr double WalkStep = 1.0;
	const FPart& Belly = Parts[3];

	// One place against a leg, with three dragons: one is not hit, one is hit on that leg and one on the belly.
	struct FPlace
	{
		const FPart* Leg = nullptr;
		int32 Degrees = 0;
		bool bTouches = false;
	};
	TArray<FPlace> Places;
	for (const FPart& Leg : Parts)
	{
		if (Leg.Near == TEXT("Hand_l") || Leg.Near == TEXT("Hand_r") || Leg.Near == TEXT("Ball_l") || Leg.Near == TEXT("Ball_r"))
		{
			// 0 degrees is the struck side of the leg and 180 the far side. At the others the player moves when the flinched bodies push.
			for (const int32 Degrees : { 0, 135, 180, 225 })
			{
				Places.Add({ &Leg, Degrees });
			}
		}
	}

	constexpr int32 PerPlace = 3;
	UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C"));
	FHerd Herd;
	if (!TestNotNull(TEXT("The player loads"), PlayerClass) || !Herd.Spawn(*this, Places.Num() * PerPlace))
	{
		return false;
	}
	TArray<ABFPlayerCharacter*> Players;
	for (const ABFBossCharacter* Dragon : Herd.Dragons)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ABFPlayerCharacter* Player = Herd.World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform(Dragon->GetActorLocation() + FVector(5000.0, 0.0, 0.0)), Params);
		Player->GetCharacterMovement()->GravityScale = 0.f;
		Player->GetCharacterMovement()->bRunPhysicsWithNoController = true;
		Player->GetCharacterMovement()->SetComponentTickEnabled(false);
		Players.Add(Player);
	}
	// Nobody possesses these players, so the dragons do not push them on their own. A player moves after the push, as in the game.
	const auto Tick = [&Herd, &Players](int32 Frames)
	{
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Herd.Tick();
			for (int32 Index = 0; Index < Players.Num(); ++Index)
			{
				Herd.Dragons[Index]->GetBodyPushOut()->PushOut(*Players[Index], TickSeconds);
				UCharacterMovementComponent* Movement = Players[Index]->GetCharacterMovement();
				Movement->TickComponent(TickSeconds, LEVELTICK_All, &Movement->PrimaryComponentTick);
			}
		}
	};
	Tick(30);

	const auto GetWayOut = [](const FPlace& Place) { return FVector(Place.Leg->Offset, 0.0).GetSafeNormal().RotateAngleAxis(Place.Degrees, FVector::UpVector); };
	for (int32 Index = 0; Index < Players.Num(); ++Index)
	{
		FPlace& Place = Places[Index / PerPlace];
		const ABFBossCharacter& Dragon = *Herd.Dragons[Index];
		const FVector Out = GetWayOut(Place);
		FVector Foot = Dragon.GetMesh()->GetBoneLocation(Place.Leg->Near);
		Foot.Z = Dragon.GetMesh()->GetComponentLocation().Z + Players[Index]->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		double Distance = WalkFrom;
		// The last place from which one more step touches the dragon.
		while (Distance > 0.0 && !Touches(Dragon, *Players[Index], Foot + Out * (Distance - WalkStep)))
		{
			Distance -= WalkStep;
		}
		Place.bTouches = Distance > 0.0 && Distance < WalkFrom;
		if (Place.bTouches)
		{
			Players[Index]->SetActorLocation(Foot + Out * Distance);
		}
	}
	Tick(10);
	TArray<FVector> Starts;
	for (const ABFPlayerCharacter* Player : Players)
	{
		Starts.Add(Player->GetActorLocation());
	}

	const auto PlayerAt = [&Herd, &Players](int32 Index) { return Players[Index]->GetActorLocation() - Herd.Dragons[Index]->GetActorLocation(); };
	// A player who stands does not sweep against the dragon. One who walks away starts inside the part that flinches over him, which must
	// neither stop him nor throw him.
	for (const bool bWalksAway : { false, true })
	{
		if (bWalksAway)
		{
			Tick(60);
			for (int32 Index = 0; Index < Players.Num(); ++Index)
			{
				Players[Index]->SetActorLocation(Starts[Index]);
				if (!TestTrue(TEXT("The floor spawns"), Herd.World.StandOnFloor(*Players[Index])))
				{
					return false;
				}
			}
			Tick(10);
		}
		for (int32 Index = 0; Index < Places.Num(); ++Index)
		{
			Herd.Hit(Index * PerPlace + 1, *Places[Index].Leg, 3);
			Herd.Hit(Index * PerPlace + 2, Belly, 3);
		}

		TArray<double> Pushes;
		TArray<double> Flinches;
		Pushes.Init(0.0, Players.Num());
		Flinches.Init(0.0, Players.Num());
		for (int32 Frame = 0; Frame < 60; ++Frame)
		{
			for (int32 Index = 0; bWalksAway && Index < Players.Num(); ++Index)
			{
				Players[Index]->AddMovementInput(GetWayOut(Places[Index / PerPlace]));
			}
			Tick(1);
			for (int32 Index = 0; Index < Players.Num(); ++Index)
			{
				const FName Measured = Index % PerPlace == 2 ? Belly.Measured : Places[Index / PerPlace].Leg->Measured;
				const int32 Quiet = Index - Index % PerPlace;
				Pushes[Index] = FMath::Max(Pushes[Index], FVector::Dist(PlayerAt(Index), PlayerAt(Quiet)));
				Flinches[Index] = FMath::Max(Flinches[Index], FVector::Dist(Herd.Bone(Index, Measured).GetLocation(), Herd.Bone(Quiet, Measured).GetLocation()));
			}
		}

		const TCHAR* const Moves = bWalksAway ? TEXT("walks away") : TEXT("stands");
		int32 Touched = 0;
		for (int32 Index = 0; Index < Players.Num(); ++Index)
		{
			const FPlace& Place = Places[Index / PerPlace];
			if (Index % PerPlace == 0 || !Place.bTouches)
			{
				continue;
			}
			++Touched;
			const TCHAR* const Struck = Index % PerPlace == 1 ? Place.Leg->Name : Belly.Name;
			const FString Label = FString::Printf(TEXT("The player %s at the %s, %d degrees, hit on the %s"), Moves, Place.Leg->Name, Place.Degrees, Struck);
			const double Walked = FVector::Dist(Players[Index]->GetActorLocation(), Starts[Index]);
			AddInfo(FString::Printf(TEXT("TABLE push|%s|at %s|%d deg|hit on %s|push_cm=%.2f|flinch_cm=%.1f|walked_cm=%.1f"), Moves, Place.Leg->Name, Place.Degrees, Struck, Pushes[Index], Flinches[Index], Walked));
			TestTrue(FString::Printf(TEXT("%s: the flinch moves the player %.1f cm"), *Label, Pushes[Index]), Pushes[Index] <= PushTolerance);
			TestTrue(FString::Printf(TEXT("%s: the part flinches (%.1f cm)"), *Label, Flinches[Index]), Flinches[Index] > 20.0);
			TestTrue(FString::Printf(TEXT("%s: the player gets away (%.1f cm)"), *Label, Walked), !bWalksAway || Walked > 200.0);
		}
		TestTrue(FString::Printf(TEXT("The player %s against the dragon in most places (%d)"), Moves, Touched), Touched >= 24);
	}
	return true;
}

bool FBFDragonHitReactionNoneTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonHitReactionTestData;

	const FPart& Head = Parts[0];
	{
		FHerd Herd;
		if (!Herd.Spawn(*this, 2))
		{
			return false;
		}
		const UBFBossAnimInstance* Struck = FHerd::Anim(Herd.Dragons[1]);
		UAbilitySystemComponent* PlayerASC = Herd.Players[1]->GetAbilitySystemComponent();
		PlayerASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetAttackPowerAttribute(), 0.f);
		Herd.Hit(1, Head, 3);
		TestFalse(TEXT("A hit without damage does not flinch"), Struck->IsHitReacting());
		PlayerASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetAttackPowerAttribute(), 100.f);
		Herd.Hit(1, Head, 3);
		TestTrue(TEXT("The same hit with damage flinches"), Struck->IsHitReacting());

		Herd.Tick(12);
		TestTrue(TEXT("The head is away"), Herd.Shift(1, TEXT("Head")).Size() > 20.0);
		Herd.Dragons[1]->ResetForRetry();
		TestFalse(TEXT("A retry leaves no flinch"), Struck->IsHitReacting());
		Herd.Tick();
		Herd.Hit(1, Head, 3);
		TestTrue(TEXT("After a retry a hit flinches again"), Struck->IsHitReacting());
	}
	{
		FHerd Herd;
		if (!Herd.Spawn(*this, 2))
		{
			return false;
		}
		const UBFBossAnimInstance* Struck = FHerd::Anim(Herd.Dragons[1]);
		FHerd::SetHP(*Herd.Dragons[1], 0.01f);
		Herd.Hit(1, Head, 3);
		TestTrue(TEXT("The hit kills the dragon"), Herd.Dragons[1]->GetAbilitySystemComponent()->HasMatchingGameplayTag(BFGameplayTags::State_Dead));
		TestFalse(TEXT("The last blow does not flinch"), Struck->IsHitReacting());
		Herd.Tick();
		Herd.Hit(1, Head, 3);
		TestFalse(TEXT("A dead dragon does not flinch"), Struck->IsHitReacting());
	}
	{
		FHerd Herd;
		if (!Herd.Spawn(*this, 2))
		{
			return false;
		}
		const UBFBossAnimInstance* Struck = FHerd::Anim(Herd.Dragons[1]);
		Herd.Hit(1, Head, 3);
		Herd.Tick(8);
		FHerd::SetHP(*Herd.Dragons[1], 0.01f);
		Herd.Hit(1, Head, 3);
		Herd.Tick(8);
		TestFalse(TEXT("What was left of the blow before is gone soon after the death"), Struck->IsHitReacting());
	}
	{
		FHerd Herd;
		if (!Herd.Spawn(*this, 1, true))
		{
			return false;
		}
		ABFBossCharacter* Dragon = Herd.Dragons[0];
		const UBFBossAnimInstance* Struck = FHerd::Anim(Dragon);
		int32 EntranceHits = 0;
		for (int32 Frame = 0; Frame < 60 && !Dragon->IsInState(BFGameplayTags::State_Awaken); ++Frame)
		{
			EntranceHits += Dragon->IsInState(BFGameplayTags::State_Dormant) ? 1 : 0;
			Herd.Hit(0, Head, 3);
			TestFalse(TEXT("A sleeping dragon does not flinch"), Struck->IsHitReacting());
			Herd.Tick();
		}
		TestTrue(TEXT("The dragon awakens"), Dragon->IsInState(BFGameplayTags::State_Awaken));
		Herd.Tick(30);
		Herd.Hit(0, Head, 3);
		TestFalse(TEXT("An awakening dragon does not flinch"), Struck->IsHitReacting());
		AddInfo(FString::Printf(TEXT("hits while asleep=%d"), EntranceHits));
	}
	return true;
}

bool FBFDragonHitReactionChoiceTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonHitReactionTestData;

	// Once through the places.
	constexpr int32 FightFrames = 49 * 60;
	constexpr int32 MaxEntranceFrames = 20 * 60;
	constexpr int32 FramesPerPlace = 7 * 60;
	// Not a divisor of anything above, so the hits fall at every moment of the attacks.
	constexpr int32 FramesPerHit = 47;
	constexpr double PlaceTolerance = 0.1;
	constexpr int32 Seed = 1;
	// Where the player stands from the dragon: distance and degrees to its right.
	const FVector2D Places[] = { FVector2D(900.0, 0.0), FVector2D(1600.0, 20.0), FVector2D(700.0, 90.0), FVector2D(900.0, 180.0), FVector2D(2600.0, 0.0), FVector2D(700.0, -90.0), FVector2D(300.0, 0.0) };

	struct FFight
	{
		TArray<FString> Changes;
		TArray<FTransform> Track;
		TSet<FString> Attacks;
		int32 AttackCount = 0;
		int32 Flinches = 0;
	};
	const auto Fight = [this, &Places](bool bHit, FFight& Out)
	{
		FHerd Herd;
		if (!Herd.Spawn(*this, 1))
		{
			return false;
		}
		ABFBossCharacter* Dragon = Herd.Dragons[0];
		ABFTrainingDummy* Player = Herd.Players[0];
		Herd.World.Spawn<APlayerController>()->Possess(Player);
		FHerd::Anim(Dragon)->SetLookAtTarget(nullptr);
		UStateTreeAIComponent* Tree = Dragon->GetStateTreeAI();
		// The engine does not fix which of the two ticks first, which moves the end of an attack by a frame from one run to the next.
		Tree->AddTickPrerequisiteComponent(Dragon->GetMesh());
		const auto Step = [&Herd](int32 Frame)
		{
			FMath::RandInit(Seed + Frame);
			Herd.Tick();
		};
		FMath::RandInit(Seed);
		Tree->StartLogic();
		FTreeRandom::Seed(*Tree, Seed);
		int32 Entrance = 0;
		for (; Entrance < MaxEntranceFrames && !Tree->GetActiveStateNames().Contains(TEXT("Phase1")); ++Entrance)
		{
			Step(Entrance);
		}
		if (!TestTrue(TEXT("The dragon reaches Phase1"), Tree->GetActiveStateNames().Contains(TEXT("Phase1"))))
		{
			return false;
		}
		FString Last;
		bool bWasAttacking = false;
		for (int32 Frame = 0; Frame < FightFrames; ++Frame)
		{
			const FVector2D& Place = Places[Frame / FramesPerPlace % UE_ARRAY_COUNT(Places)];
			const FVector Offset = FRotator(0.0, Dragon->GetActorRotation().Yaw + Place.Y, 0.0).RotateVector(FVector(Place.X, 0.0, 0.0));
			Player->SetActorLocation(FVector(Dragon->GetActorLocation().X + Offset.X, Dragon->GetActorLocation().Y + Offset.Y, Player->GetActorLocation().Z));
			if (bHit && Frame % FramesPerHit == 0)
			{
				const int32 Number = Frame / FramesPerHit;
				Herd.Hit(0, Parts[Number % UE_ARRAY_COUNT(Parts)], Number % 3 + 1);
			}
			Step(MaxEntranceFrames + Frame);
			const FString States = FString::JoinBy(Tree->GetActiveStateNames(), TEXT("/"), [](FName Name) { return Name.ToString(); });
			if (States != Last)
			{
				Out.Changes.Add(FString::Printf(TEXT("%d %s"), Frame, *States));
				Last = States;
			}
			const bool bAttacking = Dragon->GetCombat()->IsAttacking();
			if (bAttacking && !bWasAttacking)
			{
				++Out.AttackCount;
				Out.Attacks.Add(Tree->GetActiveStateNames().Last().ToString());
			}
			bWasAttacking = bAttacking;
			Out.Track.Add(Dragon->GetActorTransform());
			Out.Flinches += FHerd::Anim(Dragon)->IsHitReacting() ? 1 : 0;
		}
		Tree->StopLogic(TEXT("Test end"));
		return true;
	};

	FFight Left;
	FFight Struck;
	if (!Fight(false, Left) || !Fight(true, Struck))
	{
		return false;
	}
	int32 Same = 0;
	while (Same < Left.Changes.Num() && Same < Struck.Changes.Num() && Left.Changes[Same] == Struck.Changes[Same])
	{
		++Same;
	}
	const bool bSameChanges = Same == Left.Changes.Num() && Same == Struck.Changes.Num();
	double Apart = 0.0;
	for (int32 Frame = 0; Frame < Left.Track.Num(); ++Frame)
	{
		Apart = FMath::Max(Apart, FVector::Dist(Left.Track[Frame].GetLocation(), Struck.Track[Frame].GetLocation()));
	}
	TestTrue(FString::Printf(TEXT("The hits change no state and no moment of it (%d of %d the same; left alone: %s; struck: %s)"), Same, Left.Changes.Num(),
		Left.Changes.IsValidIndex(Same) ? *Left.Changes[Same] : TEXT("-"), Struck.Changes.IsValidIndex(Same) ? *Struck.Changes[Same] : TEXT("-")), bSameChanges);
	TestTrue(FString::Printf(TEXT("The dragon goes the same way (%.3f cm)"), Apart), Apart <= PlaceTolerance);
	TestEqual(TEXT("The dragon left alone never flinches"), Left.Flinches, 0);
	TestTrue(FString::Printf(TEXT("The struck dragon flinches (%d frames)"), Struck.Flinches), Struck.Flinches > FightFrames / 4);
	TestTrue(FString::Printf(TEXT("The dragon attacks (%d times)"), Left.AttackCount), Left.AttackCount >= 5);
	AddInfo(FString::Printf(TEXT("TABLE choice|changes=%d|same=%d|attacks=%d|flinch_frames=%d|apart_cm=%.3f"), Left.Changes.Num(), Same, Left.AttackCount, Struck.Flinches, Apart));
	AddInfo(FString::Printf(TEXT("TABLE choice_attacks|%s"), *FString::Join(Left.Attacks, TEXT(","))));
	return true;
}

#endif
