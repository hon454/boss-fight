#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFTrainingDummy.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Tests/BFTestStateTree.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonRushComboReachTest, "BossFight.Dragon.RushCombo.HitsEverywhereItIsPicked",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonRushComboStrikeTest, "BossFight.Dragon.RushCombo.NoStrikePassesThroughAPlayer",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFDragonRushComboWayTest, "BossFight.Dragon.RushCombo.GoesTheWayOfItsClip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFDragonRushComboTestData
{
	const TCHAR* const DragonClassPath = TEXT("/Game/_BossFight/Dragon/BP_Dragon.BP_Dragon_C");
	const TCHAR* const AttackPath = TEXT("/Game/_BossFight/Dragon/Data/DA_Dragon_Attack_RushCombo.DA_Dragon_Attack_RushCombo");
	constexpr float PlayerHP = 100000.f;
	const TCHAR* const TreePath = TEXT("/Game/_BossFight/Dragon/AI/ST_Dragon.ST_Dragon");

	struct FRun
	{
		// Hits in each hit window.
		TArray<int32> Hits;
		FVector End = FVector::ZeroVector;
		float YawAtLock = 0.f;
		float EndYaw = 0.f;
		// From the end of the last hit window to the end of the attack.
		float SecondsAfterHits = 0.f;
	};

	FVector At(float Distance, float Degrees)
	{
		return FRotator(0.f, Degrees, 0.f).Vector() * Distance;
	}

	// Player gives the place by the montage's position. The bodies do not push the player in these tests.
	bool PlayRush(FAutomationTestBase& Test, float FramesPerSecond, TFunctionRef<FVector(float Position)> PlayerAt, FRun& OutRun, float FirstFrame = 0.f)
	{
		const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
		UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
		if (!Test.TestNotNull(TEXT("The attack loads"), Attack) || !Test.TestNotNull(TEXT("The attack has a montage"), Attack->Montage.Get()) || !Test.TestNotNull(TEXT("The dragon's class loads"), DragonClass))
		{
			return false;
		}
		TArray<FFloatInterval> Windows;
		UBFBossAttackAbility::FindAttackIntervals(*Attack->Montage, Windows);
		if (!Test.TestEqual(TEXT("Hit windows"), Windows.Num(), 3))
		{
			return false;
		}
		const float LockAt = Windows[0].Min - Attack->FacingLockLead;
		OutRun.Hits.Init(0, Windows.Num());

		FBFTestWorld World;
		ABFTrainingDummy* Player = World.Spawn<ABFTrainingDummy>();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.CustomPreSpawnInitialization = [](AActor* Actor)
		{
			ABFBossCharacter* Boss = CastChecked<ABFBossCharacter>(Actor);
			Boss->AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
			Boss->bStartAIOnBeginPlay = false;
		};
		ABFBossCharacter* Dragon = World.Get()->SpawnActor<ABFBossCharacter>(DragonClass, FTransform::Identity, Params);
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
		const FVector Ground(0.f, 0.f, Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Dragon->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		Player->SetActorLocation(PlayerAt(0.f) + Ground);
		if (!Test.TestTrue(TEXT("The attack starts"), Dragon->GetCombat()->StartAttack(Player, Attack)))
		{
			return false;
		}

		float HP = PlayerHP;
		for (int32 Frame = 0; Frame < 10 * FMath::RoundToInt32(FramesPerSecond); ++Frame)
		{
			const float Before = AnimInstance->Montage_GetPosition(Attack->Montage);
			Player->SetActorLocation(PlayerAt(Before) + Ground);
			if (Before < LockAt)
			{
				OutRun.YawAtLock = Dragon->GetActorRotation().Yaw;
			}
			++GFrameCounter;
			// A shorter first frame moves every later frame to another part of the strikes.
			World.Get()->Tick(LEVELTICK_All, Frame == 0 && FirstFrame > 0.f ? FirstFrame : 1.f / FramesPerSecond);
			if (!AnimInstance->Montage_IsPlaying(Attack->Montage))
			{
				return true;
			}
			OutRun.End = Dragon->GetActorLocation();
			OutRun.EndYaw = Dragon->GetActorRotation().Yaw;
			const float Position = AnimInstance->Montage_GetPosition(Attack->Montage);
			OutRun.SecondsAfterHits = FMath::Max(Position - Windows.Last().Max, 0.f);
			const float NewHP = PlayerASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute());
			if (NewHP < HP)
			{
				const int32 Window = Windows.IndexOfByPredicate([Before, Position](const FFloatInterval& Candidate) { return Position >= Candidate.Min && Before <= Candidate.Max; });
				if (Test.TestTrue(FString::Printf(TEXT("The hit at %.3f is in a hit window"), Position), Window != INDEX_NONE))
				{
					++OutRun.Hits[Window];
				}
			}
			HP = NewHP;
		}
		Test.AddError(TEXT("The rush did not end"));
		return false;
	}

	FString Describe(const FRun& Run)
	{
		return FString::JoinBy(Run.Hits, TEXT("/"), [](int32 Hits) { return FString::FromInt(Hits); });
	}
}

bool FBFDragonRushComboReachTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonRushComboTestData;

	const UStateTree* Tree = LoadObject<UStateTree>(nullptr, TreePath);
	if (!TestNotNull(TEXT("The tree loads"), Tree))
	{
		return false;
	}
	const FCompactStateTreeState* State = BFTestStateTree::FindState(*Tree, TEXT("RushCombo"));
	const TOptional<BFTestStateTree::FBFTestPickRange> Range = State ? BFTestStateTree::ReadPickRange(*Tree, *State) : TOptional<BFTestStateTree::FBFTestPickRange>();
	if (!TestTrue(TEXT("The tree picks RushCombo by two distances and an angle"), Range.IsSet() && Range->Nearest < Range->Farthest))
	{
		return false;
	}
	for (const float FramesPerSecond : { 60.f, 30.f })
	{
		for (const float Degrees : { 0.f, -Range->WidestAngle, Range->WidestAngle })
		{
			const float Step = Degrees == 0.f ? 100.f : 300.f;
			for (float Distance = Range->Nearest; Distance < Range->Farthest + Step; Distance += Step)
			{
				// The farthest place is always one of them.
				Distance = FMath::Min(Distance, Range->Farthest);
				FRun Run;
				if (!PlayRush(*this, FramesPerSecond, [Distance, Degrees](float) { return At(Distance, Degrees); }, Run))
				{
					return false;
				}
				const FString Case = FString::Printf(TEXT("%.0f cm, %.0f degrees, %.0f fps: hits %s"), Distance, Degrees, FramesPerSecond, *Describe(Run));
				AddInfo(Case);
				TestTrue(Case + TEXT(", at least one"), Run.Hits.ContainsByPredicate([](int32 Hits) { return Hits > 0; }));
				TestFalse(Case + TEXT(", one in a window at most"), Run.Hits.ContainsByPredicate([](int32 Hits) { return Hits > 1; }));
			}
		}
	}
	// The third claw passes above a player who stands here.
	FRun Run;
	if (!PlayRush(*this, 60.f, [](float) { return At(3700.f, 0.f); }, Run))
	{
		return false;
	}
	TestEqual(TEXT("Hits on a player 37 m ahead"), Describe(Run), FString(TEXT("0/0/0")));
	return true;
}

bool FBFDragonRushComboStrikeTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonRushComboTestData;

	struct FSpot
	{
		int32 Strike;
		// Ahead of and to the right of the place and the facing that the dragon leaps from.
		FVector Place;
	};
	const FSpot Spots[] = { { 0, FVector(2550.f, -100.f, 0.f) }, { 1, FVector(3150.f, 100.f, 0.f) }, { 2, FVector(3370.f, -500.f, 0.f) } };
	constexpr int32 Phases = 4;
	for (const float FramesPerSecond : { 60.f, 30.f })
	{
		for (const FSpot& Spot : Spots)
		{
			for (int32 Phase = 0; Phase < Phases; ++Phase)
			{
				const float FirstFrame = (Phase + 1.f) / Phases / FramesPerSecond;
				FRun Run;
				// Straight ahead until the leap, so the dragon does not turn to the spot.
				if (!PlayRush(*this, FramesPerSecond, [&Spot](float Position) { return Position < 1.8f ? At(Spot.Place.X, 0.f) : Spot.Place; }, Run, FirstFrame))
				{
					return false;
				}
				TestEqual(FString::Printf(TEXT("Hits of strike %d at %s, %.0f fps, first frame %.4f s (%s)"), Spot.Strike + 1, *Spot.Place.ToCompactString(), FramesPerSecond, FirstFrame, *Describe(Run)),
					Run.Hits[Spot.Strike], 1);
			}
		}
	}
	return true;
}

bool FBFDragonRushComboWayTest::RunTest(const FString& Parameters)
{
	using namespace BFDragonRushComboTestData;

	const UBFBossAttackDefinition* Attack = LoadObject<UBFBossAttackDefinition>(nullptr, AttackPath);
	const UClass* DragonClass = LoadClass<ABFBossCharacter>(nullptr, DragonClassPath);
	const ABFBossCharacter* Dragon = DragonClass ? GetDefault<ABFBossCharacter>(DragonClass) : nullptr;
	const UBFBossCombatSettings* Combat = Dragon && Dragon->GetCombat() ? Dragon->GetCombat()->GetSettings() : nullptr;
	if (!TestNotNull(TEXT("The attack loads"), Attack) || !TestNotNull(TEXT("The attack has a montage"), Attack->Montage.Get()) || !TestNotNull(TEXT("The dragon has combat settings"), Combat))
	{
		return false;
	}
	const FVector ClipEnd = Attack->Montage->ExtractRootMotionFromTrackRange(0.f, Attack->Montage->GetPlayLength(), FAnimExtractContext()).GetTranslation();
	const float Leap = UBFBossAttackAbility::FindFirstHitWindowStart(*Attack->Montage) - Attack->FacingLockLead;
	constexpr float PlayerAngle = 20.f;
	FRun Run;
	// The player runs off to the side as soon as the dragon leaps.
	if (!PlayRush(*this, 60.f, [Leap](float Position) { return At(2800.f, PlayerAngle) + FVector(0.f, 650.f, 0.f) * FMath::Max(Position - Leap, 0.f); }, Run))
	{
		return false;
	}
	TestEqual(TEXT("The dragon looks at the player as it leaps"), Run.YawAtLock, PlayerAngle, 1.f);
	// The mesh looks along its Y, and its X is the dragon's left.
	const FVector Expected = FRotator(0.f, Run.YawAtLock, 0.f).RotateVector(FVector(ClipEnd.Y, -ClipEnd.X, 0.f));
	TestTrue(FString::Printf(TEXT("The dragon ends where the clip does (%s, the clip %s)"), *Run.End.ToCompactString(), *Expected.ToCompactString()), FVector::Dist2D(Run.End, Expected) < 50.f);
	TestEqual(TEXT("The dragon turns 180 degrees from the leap to the end"), FMath::Abs(FMath::FindDeltaAngleDegrees(Run.YawAtLock, Run.EndYaw)), 180.f, 2.f);

	const float Rest = Run.SecondsAfterHits + Combat->RecoverSeconds - Combat->RecoverDeviationSeconds;
	TestTrue(FString::Printf(TEXT("At least 1.5 s from the last hit window to the next attack (%.2f s)"), Rest), Rest >= 1.5f);
	return true;
}

#endif
