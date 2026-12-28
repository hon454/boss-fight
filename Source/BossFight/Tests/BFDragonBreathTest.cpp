#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFAnimNotifyState_BossLookAt.h"
#include "Boss/BFBossAnimInstance.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossProjectileDefinition.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Tests/BFTestPlayerMovement.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBreathAimTest, "BossFight.Dragon.Breath.AimsThenFollowsSlowly",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBreathDodgeTest, "BossFight.Dragon.Breath.HitsWalkingMissesRunning",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBreathReachTest, "BossFight.Dragon.Breath.ReachesWhoStops",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBreathLevelTest, "BossFight.Dragon.Breath.KeepsItsPitch",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBreathFloorTest, "BossFight.Dragon.Breath.KeepsHeadOffFloor",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonBreathTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const BreathPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_LineBreath.DA_Dragon_Attack_LineBreath");
	const FName MuzzleSocket = TEXT("BreathMuzzle");
	const TCHAR* const ProjectilePath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Projectile_Breath.DA_Dragon_Projectile_Breath");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float PlayerHP = 100000.f;
	constexpr float ReleaseSeconds = 1.f;

	struct FPlayerPath
	{
		float Distance = 0.f;
		// Degrees from the dragon's facing at the start of the attack; positive is its right.
		float Angle = 0.f;
		// Speed along the circle around the dragon, between From and Until.
		float Speed = 0.f;
		// Seconds from the start of the attack.
		float From = 0.f;
		float Until = 60.f;
		// Speed after Until.
		float SpeedAfter = 0.f;
		// Speed toward the dragon from From on. Such a path has no speed along the circle.
		float Approach = 0.f;

		float GetDistance(float Seconds) const { return FMath::Max(100.f, Distance - Approach * FMath::Max(0.f, Seconds - From)); }
		float GetWay(float Seconds) const { return Speed * (FMath::Clamp(Seconds, From, Until) - From) + SpeedAfter * FMath::Max(0.f, Seconds - Until); }
		FString Describe() const { return FString::Printf(TEXT("%.0f cm, %.0f degrees, %.0f cm/s, %.0f cm/s in"), Distance, Angle, Speed, Approach); }
	};

	struct FSample
	{
		float Position = 0.f;
		float BodyYaw = 0.f;
		float LookYaw = 0.f;
		float LookPitch = 0.f;
		float LookAlpha = 0.f;
		// From the axis of the shut mouth to the player, seen from the mouth, level.
		float AimErrorYaw = 0.f;
		// The same from the flame's axis.
		float FlameErrorYaw = 0.f;
		// How high above the player's middle the flame's axis passes.
		float PassesAbove = 0.f;
		FVector FlameDirection = FVector::ForwardVector;
	};

	// The skin of a bone and of the bones under it.
	class FSkinOfBone
	{
	public:
		FSkinOfBone(USkeletalMeshComponent& InMesh, FName Bone) : Mesh(InMesh), Lod(InMesh.GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0])
		{
			const FReferenceSkeleton& Skeleton = Mesh.GetSkeletalMeshAsset()->GetRefSkeleton();
			const int32 Root = Skeleton.FindBoneIndex(Bone);
			const FSkinWeightVertexBuffer& Weights = *Lod.GetSkinWeightVertexBuffer();
			for (const FSkelMeshRenderSection& Section : Lod.RenderSections)
			{
				for (uint32 Vertex = Section.BaseVertexIndex; Vertex < Section.BaseVertexIndex + Section.NumVertices; ++Vertex)
				{
					uint32 Heaviest = 0;
					for (uint32 Influence = 1; Influence < Weights.GetMaxBoneInfluences(); ++Influence)
					{
						Heaviest = Weights.GetBoneWeight(Vertex, Influence) > Weights.GetBoneWeight(Vertex, Heaviest) ? Influence : Heaviest;
					}
					const int32 VertexBone = Section.BoneMap[Weights.GetBoneIndex(Vertex, Heaviest)];
					if (VertexBone == Root || Skeleton.BoneIsChildOf(VertexBone, Root))
					{
						Vertices.Add(Vertex);
					}
				}
			}
		}

		int32 Num() const { return Vertices.Num(); }

		float FindLowest() const
		{
			double Lowest = TNumericLimits<float>::Max();
			for (const int32 Vertex : Vertices)
			{
				const FVector Local(USkinnedMeshComponent::GetSkinnedVertexPosition(&Mesh, Vertex, Lod, *Lod.GetSkinWeightVertexBuffer()));
				Lowest = FMath::Min(Lowest, Mesh.GetComponentTransform().TransformPosition(Local).Z);
			}
			return static_cast<float>(Lowest);
		}

	private:
		USkeletalMeshComponent& Mesh;
		FSkeletalMeshLODRenderData& Lod;
		TArray<int32> Vertices;
	};

	struct FBreathRun
	{
		// Measured only if it is set before the run: the lowest point of the head and the neck over the floor while the flame burns and after it.
		bool bMeasuresFloor = false;
		float LowestHead = TNumericLimits<float>::Max();
		float LowestAfter = TNumericLimits<float>::Max();
		TArray<FSample> Samples;
		int32 Hits = 0;
		float LastHit = -1.f;
	};

	FFloatInterval FindFlame(const UAnimMontage& Montage)
	{
		TArray<FFloatInterval> Intervals;
		UBFBossAttackAbility::FindAttackIntervals(Montage, Intervals);
		return Intervals.Num() == 1 ? Intervals[0] : FFloatInterval(-1.f, -1.f);
	}

	const FAnimNotifyEvent* FindLookAt(const UAnimMontage& Montage, float Seconds)
	{
		return Montage.Notifies.FindByPredicate([Seconds](const FAnimNotifyEvent& Notify)
		{
			return Cast<UBFAnimNotifyState_BossLookAt>(Notify.NotifyStateClass) && Notify.GetTriggerTime() <= Seconds && Seconds < Notify.GetEndTriggerTime();
		});
	}

	// What the head does in the wind-up, right before the flame and while it burns.
	struct FAims
	{
		float WindupEnd = -1.f;
		const UBFBossLookAtSettings* Follow = nullptr;
	};

	bool FindAims(FAutomationTestBase& Test, const UAnimMontage& Montage, FAims& OutAims)
	{
		const FFloatInterval Flame = FindFlame(Montage);
		if (!Test.TestTrue(TEXT("The breath has one flame"), Flame.Min > 0.f))
		{
			return false;
		}
		const FAnimNotifyEvent* Windup = FindLookAt(Montage, TickSeconds);
		const FAnimNotifyEvent* Before = FindLookAt(Montage, Flame.Min - TickSeconds);
		const FAnimNotifyEvent* Burning = FindLookAt(Montage, 0.5f * (Flame.Min + Flame.Max));
		const auto HasAim = [](const FAnimNotifyEvent* Notify, EBFBossLookAtAim Aim) { return Notify && CastChecked<UBFAnimNotifyState_BossLookAt>(Notify->NotifyStateClass)->Aim == Aim; };
		if (!Test.TestTrue(TEXT("The head follows the player in the wind-up"), HasAim(Windup, EBFBossLookAtAim::FollowTarget))
			|| !Test.TestTrue(TEXT("The head keeps the player's place right before the flame"), HasAim(Before, EBFBossLookAtAim::KeepPoint))
			|| !Test.TestTrue(TEXT("The head follows the player only sideways while the flame burns"), HasAim(Burning, EBFBossLookAtAim::FollowSideways)))
		{
			return false;
		}
		OutAims.WindupEnd = Windup->GetEndTriggerTime();
		OutAims.Follow = CastChecked<UBFAnimNotifyState_BossLookAt>(Burning->NotifyStateClass)->Settings;
		return Test.TestNotNull(TEXT("The look-at of the flame has settings"), OutAims.Follow)
			&& Test.TestTrue(TEXT("The head follows the player at a speed"), OutAims.Follow->FollowSpeedDegreesPerSecond > 0.f)
			&& Test.TestTrue(TEXT("The head eases into the follow speed"), OutAims.Follow->FollowEaseSeconds > 0.f)
			&& Test.TestTrue(TEXT("The head aims at a close player as if he stood farther away"), OutAims.Follow->Nearest.PitchDistance > 0.f);
	}

	// The settings change in one frame where two windows meet, so what turns the pose at once must be the same.
	void ExpectWindowsMakeOneLookAt(FAutomationTestBase& Test, const UAnimMontage& Montage)
	{
		TArray<const UBFBossLookAtSettings*> Windows;
		for (const FAnimNotifyEvent& Notify : Montage.Notifies)
		{
			if (const UBFAnimNotifyState_BossLookAt* LookAt = Cast<UBFAnimNotifyState_BossLookAt>(Notify.NotifyStateClass))
			{
				if (!Test.TestNotNull(TEXT("A look-at window has settings"), LookAt->Settings.Get()))
				{
					return;
				}
				Windows.Add(LookAt->Settings);
			}
		}
		if (!Test.TestTrue(TEXT("The breath has look-at windows that meet"), Windows.Num() > 1))
		{
			return;
		}
		const UBFBossLookAtSettings& First = *Windows[0];
		for (const UBFBossLookAtSettings* Settings : Windows)
		{
			const FString Pair = FString::Printf(TEXT("%s and %s"), *First.GetName(), *Settings->GetName());
			Test.TestEqual(Pair + TEXT(" turn about the same bone"), Settings->PivotBone, First.PivotBone);
			Test.TestTrue(Pair + TEXT(" share the turn over the chain in the same way"), Settings->ChainShares == First.ChainShares);
			Test.TestEqual(Pair + TEXT(" aim at the same distance"), Settings->AimDistance, First.AimDistance);
		}
	}

	bool PlayBreath(FAutomationTestBase& Test, const UBFBossAttackDefinition& Breath, const FPlayerPath& Path, FBreathRun& OutRun)
	{
		FBFTestWorld World;
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		APlayerController* PlayerController = World.Spawn<APlayerController>();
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
		const UBFBossProjectileDefinition* Projectile = LoadObject<UBFBossProjectileDefinition>(nullptr, ProjectilePath);
		const UBFBossAnimInstance* AnimInstance = Dragon ? Cast<UBFBossAnimInstance>(Dragon->GetMesh()->GetAnimInstance()) : nullptr;
		if (!Test.TestNotNull(TEXT("The projectile loads"), Projectile) || !Test.TestNotNull(TEXT("Player controller spawns"), PlayerController) || !Test.TestNotNull(TEXT("Player spawns"), Player)
			|| !Test.TestNotNull(TEXT("Dragon spawns with its anim instance"), AnimInstance) || !Test.TestNotNull(TEXT("Dragon has a controller"), Dragon->GetController()))
		{
			return false;
		}
		PlayerController->Possess(Player);
		Player->GetCharacterMovement()->GravityScale = 0.f;
		Dragon->GetCharacterMovement()->GravityScale = 0.f;
		UAbilitySystemComponent* PlayerASC = Player->GetAbilitySystemComponent();
		PlayerASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetMaxHPAttribute(), PlayerHP);
		PlayerASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetHPAttribute(), PlayerHP);

		// Both stand on the dragon's ground.
		const float PlayerZ = Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		const auto PlacePlayer = [Player, PlayerZ, &Path](float Seconds)
		{
			const float Angle = Path.Angle + FMath::RadiansToDegrees(Path.GetWay(Seconds) / Path.Distance);
			const FVector Level = FRotator(0.f, Angle, 0.f).Vector() * Path.GetDistance(Seconds);
			Player->SetActorLocation(FVector(Level.X, Level.Y, PlayerZ));
		};
		PlacePlayer(0.f);
		if (!Test.TestTrue(TEXT("The breath starts"), Dragon->GetCombat()->StartAttack(Player, &Breath)))
		{
			return false;
		}

		TOptional<FSkinOfBone> Head;
		const float FloorZ = Dragon->GetActorLocation().Z - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		if (OutRun.bMeasuresFloor)
		{
			Head.Emplace(*Dragon->GetMesh(), TEXT("Neck_01"));
			if (!Test.TestTrue(TEXT("The head and the neck have skin"), Head->Num() > 0))
			{
				return false;
			}
		}

		const FFloatInterval Flame = FindFlame(*Breath.Montage);
		const float LastPosition = Flame.Max + ReleaseSeconds + 0.2f;
		float HP = PlayerHP;
		for (int32 Frame = 1; Frame < 900; ++Frame)
		{
			PlacePlayer(Frame * TickSeconds);
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
			const float NewHP = PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
			if (NewHP < HP)
			{
				++OutRun.Hits;
				OutRun.LastHit = Frame * TickSeconds;
			}
			HP = NewHP;

			const FTransform Muzzle = Dragon->GetMesh()->GetSocketTransform(MuzzleSocket);
			const FTransform Mouth = Dragon->GetMesh()->GetSocketTransform(Projectile->SpawnBone);
			const FVector ToPlayer = Player->GetActorLocation() - Mouth.TransformPosition(Projectile->SpawnOffset);
			FSample& Sample = OutRun.Samples.AddDefaulted_GetRef();
			Sample.Position = AnimInstance->Montage_GetPosition(Breath.Montage);
			Sample.BodyYaw = Dragon->GetActorRotation().Yaw;
			Sample.LookYaw = AnimInstance->LookAtYaw;
			Sample.LookPitch = AnimInstance->LookAtPitch;
			Sample.LookAlpha = AnimInstance->LookAtAlpha;
			Sample.FlameDirection = Mouth.TransformVectorNoScale(Projectile->SpawnDirection).GetSafeNormal();
			Sample.AimErrorYaw = FMath::FindDeltaAngleDegrees(static_cast<float>(Muzzle.GetUnitAxis(EAxis::X).Rotation().Yaw),
				static_cast<float>((Player->GetActorLocation() - Muzzle.GetLocation()).Rotation().Yaw));
			Sample.FlameErrorYaw = FMath::FindDeltaAngleDegrees(static_cast<float>(Sample.FlameDirection.Rotation().Yaw),
				static_cast<float>(ToPlayer.Rotation().Yaw));
			Sample.PassesAbove = Sample.FlameDirection.Z * ToPlayer.Size2D() / FMath::Max(Sample.FlameDirection.Size2D(), UE_KINDA_SMALL_NUMBER) - ToPlayer.Z;
			if (Head && Sample.Position > Flame.Min && Sample.Position <= Flame.Max)
			{
				OutRun.LowestHead = FMath::Min(OutRun.LowestHead, Head->FindLowest() - FloorZ);
			}
			if (Head && Sample.Position > Flame.Max)
			{
				OutRun.LowestAfter = FMath::Min(OutRun.LowestAfter, Head->FindLowest() - FloorZ);
			}
			if (Sample.Position >= LastPosition)
			{
				return true;
			}
		}
		Test.AddError(FString::Printf(TEXT("%s: the breath did not play to %.2f s"), *Path.Describe(), LastPosition));
		return false;
	}

	void ExpectAimsThenFollows(FAutomationTestBase& Test, const UBFBossAttackDefinition& Breath, const FPlayerPath& Path, const TCHAR* Case)
	{
		// Blended in, and past the pose the attack starts from.
		constexpr float AimedFrom = 1.f;
		constexpr float MaxAimError = 3.f;
		constexpr float KeptTolerance = 0.01f;
		constexpr float SpeedTolerance = 0.05f;
		constexpr float MaxFlameStep = 0.5f;
		constexpr float MaxAlphaStep = 0.05f;
		// The breath aims 80 cm above the player's middle.
		constexpr float AimHeight = 80.f;
		constexpr float MaxHeightError = 20.f;
		const FFloatInterval Flame = FindFlame(*Breath.Montage);
		FAims Aims;
		FBreathRun Run;
		if (!FindAims(Test, *Breath.Montage, Aims) || !PlayBreath(Test, Breath, Path, Run))
		{
			return;
		}

		float AimError = 0.f;
		float BodyChange = 0.f;
		float LookTurn = 0.f;
		float LookSpeed = 0.f;
		float LookSpeedStep = 0.f;
		TOptional<FVector2D> LastSpeed;
		float LowestAlpha = 1.f;
		float FlameStep = 0.f;
		float AlphaStep = 0.f;
		float AlphaAtEnd = 1.f;
		const FSample* First = nullptr;
		for (int32 Index = 1; Index < Run.Samples.Num(); ++Index)
		{
			const FSample& Previous = Run.Samples[Index - 1];
			const FSample& Sample = Run.Samples[Index];
			if (Sample.Position >= AimedFrom && Sample.Position <= Aims.WindupEnd)
			{
				AimError = FMath::Max(AimError, FMath::Abs(Sample.AimErrorYaw));
			}
			// The notifies of a frame act on the next frame's pose, so the frame that crosses the start is the first one of the flame.
			if (Sample.Position > Flame.Min && Sample.Position <= Flame.Max)
			{
				First = First ? First : &Sample;
				BodyChange = FMath::Max(BodyChange, FMath::Abs(FMath::FindDeltaAngleDegrees(First->BodyYaw, Sample.BodyYaw)));
				if (First != &Sample)
				{
					const FVector2D Speed = FVector2D(Sample.LookYaw - Previous.LookYaw, Sample.LookPitch - Previous.LookPitch) / TickSeconds;
					LookSpeed = FMath::Max(LookSpeed, static_cast<float>(Speed.Size()));
					LookSpeedStep = LastSpeed ? FMath::Max(LookSpeedStep, static_cast<float>(FVector2D::Distance(Speed, *LastSpeed))) : 0.f;
					LastSpeed = Speed;
				}
				LookTurn = Sample.LookYaw - First->LookYaw;
				LowestAlpha = FMath::Min(LowestAlpha, Sample.LookAlpha);
				FlameStep = FMath::Max(FlameStep, static_cast<float>(FMath::RadiansToDegrees(FMath::Acos(FMath::Min(1.0, Sample.FlameDirection.Dot(Previous.FlameDirection))))));
			}
			if (Sample.Position > Flame.Max)
			{
				AlphaStep = FMath::Max(AlphaStep, FMath::Abs(Sample.LookAlpha - Previous.LookAlpha));
				AlphaAtEnd = Sample.LookAlpha;
			}
		}
		if (!Test.TestNotNull(FString::Printf(TEXT("%s: the flame burns"), Case), First))
		{
			return;
		}
		Test.AddInfo(FString::Printf(TEXT("%s (%s): aim error %.2f, body %.2f and look %.2f/%.2f at the flame, then body %.4f, look %.2f at up to %.3f a second, %.3f more in a frame, flame step %.3f degrees; release step %.3f"), Case,
			*Path.Describe(), AimError, First->BodyYaw, First->LookYaw, First->LookPitch, BodyChange, LookTurn, LookSpeed, LookSpeedStep, FlameStep, AlphaStep));
		Test.TestTrue(FString::Printf(TEXT("%s: the mouth points at the player through the wind-up (%.2f degrees off)"), Case, AimError), AimError <= MaxAimError);
		if (Path.Speed == 0.f)
		{
			Test.TestTrue(FString::Printf(TEXT("%s: a standing player is hit (%d hits)"), Case, Run.Hits), Run.Hits > 0);
			Test.TestTrue(FString::Printf(TEXT("%s: the flame starts at the player's height (%.1f cm above the middle)"), Case, First->PassesAbove),
				FMath::Abs(First->PassesAbove - AimHeight) <= MaxHeightError);
			Test.TestTrue(FString::Printf(TEXT("%s: the flame starts on the player (%.2f degrees off)"), Case, First->FlameErrorYaw), FMath::Abs(First->FlameErrorYaw) <= MaxAimError);
		}
		Test.TestTrue(FString::Printf(TEXT("%s: the body does not turn while the flame burns (%.4f degrees)"), Case, BodyChange), BodyChange <= KeptTolerance);
		const float FollowSpeed = Aims.Follow->FollowSpeedDegreesPerSecond;
		const float MaxSpeedStep = FollowSpeed / Aims.Follow->FollowEaseSeconds * TickSeconds;
		Test.TestTrue(FString::Printf(TEXT("%s: the head turns no faster than %.1f degrees a second (%.3f)"), Case, FollowSpeed, LookSpeed), LookSpeed <= FollowSpeed + SpeedTolerance);
		Test.TestTrue(FString::Printf(TEXT("%s: the head comes up to its speed and turns back over the ease time (%.3f degrees a second in a frame, at most %.3f)"), Case, LookSpeedStep, MaxSpeedStep),
			LookSpeedStep <= MaxSpeedStep + SpeedTolerance);
		if (Path.Speed != 0.f && Path.SpeedAfter == 0.f)
		{
			Test.TestTrue(FString::Printf(TEXT("%s: the head goes after the player while the flame burns (%.2f degrees)"), Case, LookTurn), LookTurn * Path.Speed > 0.f && FMath::Abs(LookTurn) > 1.f);
		}
		Test.TestTrue(FString::Printf(TEXT("%s: the look-at keeps its full weight while the flame burns (%.3f)"), Case, LowestAlpha), LowestAlpha >= 1.f - UE_KINDA_SMALL_NUMBER);
		Test.TestTrue(FString::Printf(TEXT("%s: the flame does not jump (%.3f degrees in a frame)"), Case, FlameStep), FlameStep <= MaxFlameStep);
		Test.TestTrue(FString::Printf(TEXT("%s: the look-at lets go a little at a time (%.3f in a frame)"), Case, AlphaStep), AlphaStep <= MaxAlphaStep);
		Test.TestEqual(FString::Printf(TEXT("%s: the look-at has let go %.1f s after the flame"), Case, ReleaseSeconds), AlphaAtEnd, 0.f);
	}
}

bool FBFDragonBreathAimTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonBreathTestData;

	const UBFBossAttackDefinition* Breath = LoadObject<UBFBossAttackDefinition>(nullptr, BreathPath);
	const UBFPlayerMovementSettings* Movement = BFLoadPlayerMovement(*this);
	if (!Movement || !TestNotNull(TEXT("The breath loads"), Breath) || !TestTrue(TEXT("The breath has one flame"), FindFlame(*Breath->Montage).Min > 0.f))
	{
		return false;
	}
	ExpectWindowsMakeOneLookAt(*this, *Breath->Montage);
	ExpectAimsThenFollows(*this, *Breath, {2000.f, 30.f, 0.f}, TEXT("To the right"));
	ExpectAimsThenFollows(*this, *Breath, {1700.f, 0.f, Movement->RunSpeed}, TEXT("Running"));
	const FFloatInterval Flame = FindFlame(*Breath->Montage);
	ExpectAimsThenFollows(*this, *Breath, {2500.f, 0.f, Movement->RunSpeed, 0.f, 0.5f * (Flame.Min + Flame.Max), -Movement->RunSpeed}, TEXT("Running and turning back"));

	// A body that does not turn leaves the whole angle to the neck, so the flame starts with the head turned.
	UBFBossAttackDefinition* Planted = DuplicateObject<UBFBossAttackDefinition>(Breath, GetTransientPackage());
	Planted->TrackingRate = 0.f;
	ExpectAimsThenFollows(*this, *Planted, {2500.f, 25.f, 0.f}, TEXT("Head turned right"));
	ExpectAimsThenFollows(*this, *Planted, {2500.f, -25.f, 0.f}, TEXT("Head turned left"));
	return true;
}

bool FBFDragonBreathDodgeTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonBreathTestData;

	const UBFBossAttackDefinition* Breath = LoadObject<UBFBossAttackDefinition>(nullptr, BreathPath);
	const UBFPlayerMovementSettings* Movement = BFLoadPlayerMovement(*this);
	if (!Movement || !TestNotNull(TEXT("The breath loads"), Breath))
	{
		return false;
	}
	const float WalkSpeed = Movement->WalkSpeed;
	const float RunSpeed = Movement->RunSpeed;
	for (const float Distance : {1700.f, 3500.f})
	{
		FBreathRun Run;
		const FPlayerPath Path{Distance, 0.f, 0.f};
		if (PlayBreath(*this, *Breath, Path, Run))
		{
			AddInfo(FString::Printf(TEXT("Standing (%s): %d hits"), *Path.Describe(), Run.Hits));
			TestTrue(FString::Printf(TEXT("A standing player is hit (%s, %d hits)"), *Path.Describe(), Run.Hits), Run.Hits > 0);
		}
	}
	struct FCase
	{
		FPlayerPath Path;
		bool bHit;
	};
	const FCase Cases[] = {
		{ { 1700.f, 0.f, WalkSpeed }, true }, { { 1700.f, 0.f, -WalkSpeed }, true }, { { 2500.f, 0.f, WalkSpeed }, true }, { { 2500.f, 0.f, -WalkSpeed }, true },
		{ { 1700.f, 0.f, RunSpeed }, false }, { { 1700.f, 0.f, -RunSpeed }, false }, { { 2500.f, 0.f, RunSpeed }, false }, { { 2500.f, 0.f, -RunSpeed }, false }, { { 3500.f, 0.f, RunSpeed }, false }, { { 3500.f, 0.f, -RunSpeed }, false }
	};
	for (const FCase& Case : Cases)
	{
		FBreathRun Run;
		if (PlayBreath(*this, *Breath, Case.Path, Run))
		{
			TestEqual(FString::Printf(TEXT("A player who moves sideways is hit (%s, %d hits)"), *Case.Path.Describe(), Run.Hits), Run.Hits > 0, Case.bHit);
		}
	}
	return true;
}

bool FBFDragonBreathReachTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonBreathTestData;

	const UBFBossAttackDefinition* Breath = LoadObject<UBFBossAttackDefinition>(nullptr, BreathPath);
	const UBFPlayerMovementSettings* Movement = BFLoadPlayerMovement(*this);
	FAims Aims;
	if (!Movement || !TestNotNull(TEXT("The breath loads"), Breath) || !FindAims(*this, *Breath->Montage, Aims))
	{
		return false;
	}
	const FFloatInterval Flame = FindFlame(*Breath->Montage);
	struct FCase
	{
		float Distance;
		// Long enough to get out of the flame of a head that stands still.
		float StepSeconds;
	};
	for (const auto& [Distance, StepSeconds] : { FCase{ 1700.f, 0.75f }, FCase{ 2500.f, 1.f }, FCase{ 3500.f, 1.25f } })
	{
		for (const float Speed : {Movement->RunSpeed, -Movement->RunSpeed})
		{
			FBreathRun Run;
			const FPlayerPath Path{Distance, 0.f, Speed, Flame.Min, Flame.Min + StepSeconds};
			if (PlayBreath(*this, *Breath, Path, Run))
			{
				TestTrue(FString::Printf(TEXT("The flame comes back to a player who stepped out of it and stopped (%s, %d hits, the last %.2f s after he stopped)"), *Path.Describe(), Run.Hits,
					Run.LastHit - Path.Until), Run.LastHit > Path.Until);
			}
		}
	}
	return true;
}

bool FBFDragonBreathLevelTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonBreathTestData;

	const UBFBossAttackDefinition* Breath = LoadObject<UBFBossAttackDefinition>(nullptr, BreathPath);
	const UBFPlayerMovementSettings* Movement = BFLoadPlayerMovement(*this);
	FAims Aims;
	if (!Movement || !TestNotNull(TEXT("The breath loads"), Breath) || !FindAims(*this, *Breath->Montage, Aims))
	{
		return false;
	}
	const FFloatInterval Flame = FindFlame(*Breath->Montage);
	const float Nearest = Aims.Follow->Nearest.PitchDistance;
	const float FollowSpeed = Aims.Follow->FollowSpeedDegreesPerSecond;
	constexpr float SpeedTolerance = 0.05f;
	constexpr float PitchTolerance = 0.5f;
	constexpr float KeptTolerance = 0.01f;
	// Blended in, and past the pose the attack starts from.
	constexpr float AimedFrom = 1.f;
	// A smaller step cannot be seen.
	constexpr float SmallestVisibleStepDegrees = 0.05f;
	// The clip's sway and a player who changes his direction turn the head back a few times. A head that trembles turns back in every other frame.
	constexpr int32 MaxTurnsBack = 20;
	// Who stays this close is under the flame.
	constexpr float Under = 1200.f;

	struct FCase
	{
		FPlayerPath Path;
		bool bStaysUnder = false;
	};
	const auto Approaching = [](float Distance, float Speed, float From)
	{
		FPlayerPath Path{ Distance };
		Path.Approach = Speed;
		Path.From = From;
		return Path;
	};
	const FCase Cases[] = {
		{ { Nearest } },
		{ { 600.f }, true }, { { Under }, true }, { { Under, 45.f }, true },
		{ { 1000.f, -20.f, Movement->WalkSpeed, Flame.Min - 1.5f } }, { { 1000.f, 20.f, -Movement->RunSpeed, Flame.Min - 1.5f } },
		{ Approaching(Nearest, Movement->RunSpeed, 0.f) }, { Approaching(Nearest, Movement->RunSpeed, Aims.WindupEnd) }, { Approaching(Nearest, -Movement->RunSpeed, Aims.WindupEnd) },
	};
	TOptional<float> NearestPitch;
	for (const FCase& Case : Cases)
	{
		FBreathRun Run;
		if (!PlayBreath(*this, *Breath, Case.Path, Run))
		{
			continue;
		}
		const FString Name = Case.Path.Describe();
		TOptional<float> FirstPitch;
		FFloatInterval Look;
		int32 TurnsBack = 0;
		float LastStep = 0.f;
		float Speed = 0.f;
		for (int32 Index = 1; Index < Run.Samples.Num() && Run.Samples[Index].Position <= Flame.Max; ++Index)
		{
			const FSample& Sample = Run.Samples[Index];
			const float Step = Sample.LookYaw - Run.Samples[Index - 1].LookYaw;
			if (Sample.Position > AimedFrom && FMath::Abs(Step) >= SmallestVisibleStepDegrees)
			{
				TurnsBack += Step * LastStep < 0.f ? 1 : 0;
				LastStep = Step;
			}
			if (Sample.Position > Flame.Min)
			{
				FirstPitch = FirstPitch.Get(static_cast<float>(Sample.FlameDirection.Rotation().Pitch));
				Look.Include(Sample.LookPitch);
				Speed = FMath::Max(Speed, FMath::Abs(Step) / TickSeconds);
			}
		}
		if (!TestTrue(FString::Printf(TEXT("The flame burns (%s)"), *Name), FirstPitch.IsSet()))
		{
			continue;
		}
		NearestPitch = NearestPitch.Get(FirstPitch.GetValue());
		AddInfo(FString::Printf(TEXT("%s: the flame starts %.2f degrees down, the look keeps %.4f degrees, %d turns back, %.3f degrees a second, %d hits"), *Name, -FirstPitch.GetValue(), Look.Size(), TurnsBack, Speed, Run.Hits));
		// A player who leaves was at the nearest distance when the head took his place.
		TestEqual(FString::Printf(TEXT("The flame starts as far down as for a player at the nearest distance (%s)"), *Name), FirstPitch.GetValue(), NearestPitch.GetValue(), PitchTolerance);
		TestTrue(FString::Printf(TEXT("The head goes neither up nor down while the flame burns (%s, %.4f degrees)"), *Name, Look.Size()), Look.Size() <= KeptTolerance);
		TestTrue(FString::Printf(TEXT("The head does not tremble (%s, %d turns back)"), *Name, TurnsBack), TurnsBack <= MaxTurnsBack);
		TestTrue(FString::Printf(TEXT("The head turns no faster than %.1f degrees a second from the first flame on (%s, %.3f)"), FollowSpeed, *Name, Speed), Speed <= FollowSpeed + SpeedTolerance);
		if (Case.bStaysUnder)
		{
			TestEqual(FString::Printf(TEXT("The flame passes over a player who stays close to the head (%s)"), *Name), Run.Hits, 0);
		}
	}
	return true;
}

bool FBFDragonBreathFloorTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonBreathTestData;

	const UBFBossAttackDefinition* Breath = LoadObject<UBFBossAttackDefinition>(nullptr, BreathPath);
	const UBFPlayerMovementSettings* Movement = BFLoadPlayerMovement(*this);
	if (!Movement || !TestNotNull(TEXT("The breath loads"), Breath))
	{
		return false;
	}
	// The head turns the farthest after a player this close.
	constexpr float Close = 1000.f;
	// The fin of the chin goes this deep when the clip shuts the jaw close to the floor (Q-121).
	constexpr float MaxDepth = 68.f;
	for (const float Speed : {0.f, Movement->RunSpeed, -Movement->RunSpeed})
	{
		FBreathRun Run;
		Run.bMeasuresFloor = true;
		const FPlayerPath Path{Close, 0.f, Speed};
		if (!PlayBreath(*this, *Breath, Path, Run))
		{
			continue;
		}
		TestTrue(FString::Printf(TEXT("The head and the neck stay off the floor while the flame burns (%s, %.1f cm)"), *Path.Describe(), Run.LowestHead), Run.LowestHead > 0.f);
		TestTrue(FString::Printf(TEXT("The chin goes no deeper into the floor after the flame than the clip takes it (%s, %.1f cm)"), *Path.Describe(), Run.LowestAfter), Run.LowestAfter >= -MaxDepth);
	}
	return true;
}

#endif
