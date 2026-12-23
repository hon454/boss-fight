#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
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
#include "Tests/BFDragonFlameTest.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBreathAimTest, "BossFight.Dragon.Breath.AimsThenKeepsDirection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBreathDodgeTest, "BossFight.Dragon.Breath.HitsStandingMissesWalking",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonBreathSourceTest, "BossFight.Dragon.Breath.FlameAndHitsShareOrigin",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonBreathTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const BreathPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_LineBreath.DA_Dragon_Attack_LineBreath");
	const FName MuzzleSocket = TEXT("BreathMuzzle");
	const TCHAR* const ProjectilePath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Projectile_Breath.DA_Dragon_Projectile_Breath");
	const TCHAR* const CuePath = TEXT("/Game/_BossFight/Dragon/Cues/GC_Dragon_Breath.GC_Dragon_Breath_C");
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float PlayerHP = 100000.f;
	constexpr float WalkSpeed = 150.f;
	constexpr float RunSpeed = 430.f;
	// The look-at lets go over 0.8 s after the last flame.
	constexpr float ReleaseSeconds = 1.f;

	struct FPlayerPath
	{
		float Distance = 0.f;
		// Degrees from the dragon's facing at the start of the attack; positive is its right.
		float Angle = 0.f;
		// Speed along the circle around the dragon, from the start of the attack to its end.
		float Speed = 0.f;

		FString Describe() const { return FString::Printf(TEXT("%.0f cm, %.0f degrees, %.0f cm/s"), Distance, Angle, Speed); }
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

	struct FBreathRun
	{
		TArray<FSample> Samples;
		int32 Hits = 0;
	};

	FFloatInterval FindFlame(const UAnimMontage& Montage)
	{
		TArray<FFloatInterval> Intervals;
		UBFBossAttackAbility::FindAttackIntervals(Montage, Intervals);
		return Intervals.Num() == 1 ? Intervals[0] : FFloatInterval(-1.f, -1.f);
	}

	float FindEndOfFollowing(const UAnimMontage& Montage)
	{
		float End = -1.f;
		for (const FAnimNotifyEvent& Notify : Montage.Notifies)
		{
			const UBFAnimNotifyState_BossLookAt* LookAt = Cast<UBFAnimNotifyState_BossLookAt>(Notify.NotifyStateClass);
			if (LookAt && LookAt->Aim == EBFBossLookAtAim::FollowTarget)
			{
				End = FMath::Max(End, Notify.GetEndTriggerTime());
			}
		}
		return End;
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
			const float Angle = Path.Angle + FMath::RadiansToDegrees(Path.Speed * Seconds / Path.Distance);
			const FVector Level = FRotator(0.f, Angle, 0.f).Vector() * Path.Distance;
			Player->SetActorLocation(FVector(Level.X, Level.Y, PlayerZ));
		};
		PlacePlayer(0.f);
		if (!Test.TestTrue(TEXT("The breath starts"), Dragon->GetCombat()->StartAttack(Player, &Breath)))
		{
			return false;
		}

		const float LastPosition = FindFlame(*Breath.Montage).Max + ReleaseSeconds + 0.2f;
		float HP = PlayerHP;
		for (int32 Frame = 1; Frame < 900; ++Frame)
		{
			PlacePlayer(Frame * TickSeconds);
			++GFrameCounter;
			World.Get()->Tick(LEVELTICK_All, TickSeconds);
			const float NewHP = PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
			OutRun.Hits += NewHP < HP ? 1 : 0;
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
			if (Sample.Position >= LastPosition)
			{
				return true;
			}
		}
		Test.AddError(FString::Printf(TEXT("%s: the breath did not play to %.2f s"), *Path.Describe(), LastPosition));
		return false;
	}

	void ExpectAimsThenKeeps(FAutomationTestBase& Test, const UBFBossAttackDefinition& Breath, const FPlayerPath& Path, const TCHAR* Case)
	{
		// Blended in, and past the pose the attack starts from.
		constexpr float AimedFrom = 1.f;
		constexpr float MaxAimError = 3.f;
		constexpr float KeptTolerance = 0.01f;
		constexpr float MaxFlameStep = 0.5f;
		constexpr float MaxAlphaStep = 0.05f;
		// The breath aims 80 cm above the player's middle.
		constexpr float AimHeight = 80.f;
		constexpr float MaxHeightError = 20.f;
		const FFloatInterval Flame = FindFlame(*Breath.Montage);
		const float FollowEnd = FindEndOfFollowing(*Breath.Montage);
		FBreathRun Run;
		if (!PlayBreath(Test, Breath, Path, Run))
		{
			return;
		}

		float AimError = 0.f;
		float BodyChange = 0.f;
		float LookChange = 0.f;
		float LowestAlpha = 1.f;
		float FlameStep = 0.f;
		float AlphaStep = 0.f;
		float AlphaAtEnd = 1.f;
		const FSample* First = nullptr;
		for (int32 Index = 1; Index < Run.Samples.Num(); ++Index)
		{
			const FSample& Previous = Run.Samples[Index - 1];
			const FSample& Sample = Run.Samples[Index];
			if (Sample.Position >= AimedFrom && Sample.Position <= FollowEnd)
			{
				AimError = FMath::Max(AimError, FMath::Abs(Sample.AimErrorYaw));
			}
			// The notifies of a frame act on the next frame's pose, so the frame that crosses the start is the first one of the flame.
			if (Sample.Position > Flame.Min && Sample.Position <= Flame.Max)
			{
				First = First ? First : &Sample;
				BodyChange = FMath::Max(BodyChange, FMath::Abs(FMath::FindDeltaAngleDegrees(First->BodyYaw, Sample.BodyYaw)));
				LookChange = FMath::Max3(LookChange, FMath::Abs(Sample.LookYaw - First->LookYaw), FMath::Abs(Sample.LookPitch - First->LookPitch));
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
		Test.AddInfo(FString::Printf(TEXT("%s (%s): aim error %.2f, body %.2f and look %.2f/%.2f at the flame, then body %.4f, look %.4f, flame step %.3f degrees; release step %.3f"), Case,
			*Path.Describe(), AimError, First->BodyYaw, First->LookYaw, First->LookPitch, BodyChange, LookChange, FlameStep, AlphaStep));
		Test.TestTrue(FString::Printf(TEXT("%s: the mouth points at the player through the wind-up (%.2f degrees off)"), Case, AimError), AimError <= MaxAimError);
		if (Path.Speed == 0.f)
		{
			Test.TestTrue(FString::Printf(TEXT("%s: the flame starts at the player's height (%.1f cm above the middle)"), Case, First->PassesAbove),
				FMath::Abs(First->PassesAbove - AimHeight) <= MaxHeightError);
			Test.TestTrue(FString::Printf(TEXT("%s: the flame starts on the player (%.2f degrees off)"), Case, First->FlameErrorYaw), FMath::Abs(First->FlameErrorYaw) <= MaxAimError);
		}
		Test.TestTrue(FString::Printf(TEXT("%s: the body does not turn while the flame burns (%.4f degrees)"), Case, BodyChange), BodyChange <= KeptTolerance);
		Test.TestTrue(FString::Printf(TEXT("%s: the look-at angles do not change while the flame burns (%.4f degrees)"), Case, LookChange), LookChange <= KeptTolerance);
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
	if (!TestNotNull(TEXT("The breath loads"), Breath) || !TestTrue(TEXT("The breath has one flame"), FindFlame(*Breath->Montage).Min > 0.f)
		|| !TestTrue(TEXT("The head follows the player in the wind-up"), FindEndOfFollowing(*Breath->Montage) > 0.f))
	{
		return false;
	}
	ExpectWindowsMakeOneLookAt(*this, *Breath->Montage);
	ExpectAimsThenKeeps(*this, *Breath, {2000.f, 0.f, 0.f}, TEXT("In front"));
	ExpectAimsThenKeeps(*this, *Breath, {2000.f, 30.f, 0.f}, TEXT("To the right"));
	ExpectAimsThenKeeps(*this, *Breath, {2000.f, -30.f, 0.f}, TEXT("To the left"));
	ExpectAimsThenKeeps(*this, *Breath, {1700.f, 0.f, RunSpeed}, TEXT("Running"));

	// A body that does not turn leaves the whole angle to the neck, so the flame starts with the head turned.
	UBFBossAttackDefinition* Planted = DuplicateObject<UBFBossAttackDefinition>(Breath, GetTransientPackage());
	Planted->TrackingRate = 0.f;
	ExpectAimsThenKeeps(*this, *Planted, {2500.f, 25.f, 0.f}, TEXT("Head turned right"));
	ExpectAimsThenKeeps(*this, *Planted, {2500.f, -25.f, 0.f}, TEXT("Head turned left"));
	return true;
}

bool FBFDragonBreathSourceTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonBreathTestData;

	BFDragonFlameTest::ExpectFlameAndHitsShareOrigin(*this, CuePath, ProjectilePath, BFGameplayTags::GameplayCue_Dragon_Breath);
	return true;
}

bool FBFDragonBreathDodgeTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonBreathTestData;

	const UBFBossAttackDefinition* Breath = LoadObject<UBFBossAttackDefinition>(nullptr, BreathPath);
	if (!TestNotNull(TEXT("The breath loads"), Breath))
	{
		return false;
	}
	for (const float Distance : {1700.f, 2500.f, 3500.f})
	{
		FBreathRun Run;
		const FPlayerPath Path{Distance, 0.f, 0.f};
		if (PlayBreath(*this, *Breath, Path, Run))
		{
			AddInfo(FString::Printf(TEXT("Standing (%s): %d hits"), *Path.Describe(), Run.Hits));
			TestTrue(FString::Printf(TEXT("A standing player is hit (%s, %d hits)"), *Path.Describe(), Run.Hits), Run.Hits > 0);
		}
	}
	for (const float Distance : {1700.f, 2100.f, 2500.f})
	{
		for (const float Speed : {WalkSpeed, -WalkSpeed})
		{
			FBreathRun Run;
			const FPlayerPath Path{Distance, 0.f, Speed};
			if (PlayBreath(*this, *Breath, Path, Run))
			{
				TestEqual(FString::Printf(TEXT("Hits on a player who walks sideways (%s)"), *Path.Describe()), Run.Hits, 0);
			}
		}
	}
	return true;
}

#endif
