#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimSequence.h"
#include "Character/BFPlayerAnimInstance.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFPlayerMovementRules.h"
#include "Character/BFPlayerMovementSettings.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFLockOnComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Tests/BFTestLockOnTarget.h"
#include "Tests/BFTestStaminaCheat.h"
#include "Tests/BFTestWorld.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTurnInPlaceRulesTest, "BossFight.MovementAndCamera.TurnInPlace.Rules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTurnInPlaceSprintStopRulesTest, "BossFight.MovementAndCamera.TurnInPlace.SprintStopRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTurnInPlaceFeetTest, "BossFight.MovementAndCamera.TurnInPlace.Feet",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTurnInPlaceStandingTest, "BossFight.MovementAndCamera.TurnInPlace.Standing",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTurnInPlaceActionsTest, "BossFight.MovementAndCamera.TurnInPlace.Actions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTurnInPlaceSprintStopTest, "BossFight.MovementAndCamera.TurnInPlace.SprintStop",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFTurnInPlaceDodgesTest, "BossFight.MovementAndCamera.TurnInPlace.DodgesAreUnchanged",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFTurnInPlaceTestData
{
	const TCHAR* const DragonMeshPath = TEXT("/Game/_ThirdParty/UltimateDragonBoss/Meshes/SK_Dragon.SK_Dragon");
	const FName HeadBone(TEXT("Head"));
	constexpr float TickSeconds = 1.f / 60.f;
	constexpr float SameYaw = 0.1f;
	constexpr double HeadDistance = 800.0;
	// Settings keep their times as floats, so a whole number of frames may come out one short.
	constexpr int32 SpareFrames = 2;

	int32 ToFrames(float Seconds) { return FMath::CeilToInt32(Seconds / TickSeconds); }
	float GetOff(float From, float To) { return FMath::Abs(FMath::FindDeltaAngleDegrees(From, To)); }

	class FScopedStepTurn
	{
	public:
		explicit FScopedStepTurn(bool bOn)
			: Variable(IConsoleManager::Get().FindConsoleVariable(TEXT("bf.LockOn.StepTurn")))
			, bPrevious(Variable->GetBool())
		{
			Variable->Set(bOn, ECVF_SetByConsole);
		}
		~FScopedStepTurn() { Variable->Set(bPrevious, ECVF_SetByConsole); }

	private:
		IConsoleVariable* Variable;
		bool bPrevious;
	};

	FBFTurnInPlaceSettings MakeSettings()
	{
		FBFTurnInPlaceSettings Settings;
		Settings.StartAngle = 45.f;
		Settings.HalfTurnClipAngle = 100.f;
		Settings.QuarterTurnSeconds = 0.17f;
		Settings.HalfTurnSeconds = 0.27f;
		Settings.ClipSeconds = 0.8f;
		Settings.SprintStopDelaySeconds = 1.3f;
		return Settings;
	}

	// The player stands on a floor, locked on to the head of a dragon mesh in its reference pose. The tests move the head round the player.
	struct FFixture
	{
		FBFScopedStaminaCostWaive Waive{ 1 };
		FScopedStepTurn StepTurn;
		FBFTestWorld World;
		ABFPlayerCharacter* Player = nullptr;
		ABFTestLockOnTarget* Target = nullptr;

		explicit FFixture(bool bStepTurnOn)
			: StepTurn(bStepTurnOn)
		{
		}

		bool Spawn(FAutomationTestBase& Test)
		{
			UClass* PlayerClass = LoadClass<ABFPlayerCharacter>(nullptr, BFTestWorldData::PlayerBlueprintClassPath);
			USkeletalMesh* DragonMesh = LoadObject<USkeletalMesh>(nullptr, DragonMeshPath);
			if (!Test.TestNotNull(TEXT("The player loads"), PlayerClass) || !Test.TestNotNull(TEXT("SK_Dragon loads"), DragonMesh))
			{
				return false;
			}
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Player = World.Get()->SpawnActor<ABFPlayerCharacter>(PlayerClass, FTransform::Identity, Params);
			APlayerController* Controller = World.Spawn<APlayerController>();
			Target = ABFTestLockOnTarget::SpawnTestTarget(World.Get(), DragonMesh, FTransform::Identity, { HeadBone });
			if (!Test.TestNotNull(TEXT("The player spawns"), Player) || !Test.TestNotNull(TEXT("The controller spawns"), Controller) || !Test.TestNotNull(TEXT("The target spawns"), Target)
				|| !Test.TestTrue(TEXT("The player stands on a floor"), World.StandOnFloor(*Player)))
			{
				return false;
			}
			Controller->SetAsLocalPlayerController();
			Controller->Possess(Player);
			PutHead(0.f);
			Tick();
			Player->GetLockOn()->ToggleLockOn();
			Tick(5);
			return Test.TestTrue(TEXT("The player locks on to the head"), Player->GetLockOn()->GetTarget() == Target)
				&& Test.TestTrue(TEXT("The body starts toward the head"), GetBodyOff() <= SameYaw);
		}

		void Tick(int32 Frames = 1)
		{
			for (int32 Frame = 0; Frame < Frames; ++Frame)
			{
				World.Get()->Tick(LEVELTICK_All, TickSeconds);
				++GFrameCounter;
			}
		}

		// Yaw in the world, from the player.
		void PutHead(float Yaw)
		{
			const FVector Head = Player->GetActorLocation() + FRotator(0.f, Yaw, 0.f).Vector() * HeadDistance;
			Target->AddActorWorldOffset((Head - Target->GetPointLocationForTest(HeadBone)) * FVector(1.0, 1.0, 0.0));
		}
		void PutHeadOff(float Degrees) { PutHead(GetYaw() + Degrees); }
		float GetYaw() const { return Player->GetActorRotation().Yaw; }
		float GetHeadYaw() const { return Player->GetLockOn()->GetFacingYaw().Get(0.f); }
		float GetBodyOff() const { return GetOff(GetYaw(), GetHeadYaw()); }
		bool IsTurning() const { return Player->GetTurnInPlace().bPlaying; }
		const UBFPlayerMovementSettings& GetSettings() const { return *Player->MovementSettings; }
		bool Has(const FGameplayTag& Tag) const { return Player->GetBFAbilitySystemComponent()->HasMatchingGameplayTag(Tag); }
		void Press(const FGameplayTag& InputTag)
		{
			Player->InputTagPressed(InputTag);
			Player->InputTagReleased(InputTag);
		}
		void Walk(const FVector2D& Stick, int32 Frames)
		{
			for (int32 Frame = 0; Frame < Frames; ++Frame)
			{
				Player->ApplyMoveInput(Stick);
				Tick();
			}
		}
		bool TickUntil(const FGameplayTag& Tag)
		{
			constexpr int32 MaxFrames = 240;
			for (int32 Frame = 0; Frame < MaxFrames && !Has(Tag); ++Frame)
			{
				Tick();
			}
			return Has(Tag);
		}
		// The stick runs the player straight away from the head.
		bool SprintAway()
		{
			Player->GetController()->SetControlRotation(FRotator(0.f, GetHeadYaw(), 0.f));
			Player->InputTagPressed(BFGameplayTags::InputTag_Dodge);
			Walk(FVector2D(0.f, -1.f), 60);
			return Has(BFGameplayTags::State_Sprint) && Has(BFGameplayTags::State_LockOn) && GetBodyOff() > 170.f;
		}
		void StopSprint()
		{
			Player->InputTagReleased(BFGameplayTags::InputTag_Dodge);
			Player->ApplyMoveInput(FVector2D::ZeroVector);
		}
	};
}

bool FBFTurnInPlaceRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFPlayerMovementRules;
	using namespace BFTurnInPlaceTestData;

	const FBFTurnInPlaceSettings Settings = MakeSettings();
	constexpr float Step = 0.01f;
	// The yaw after Seconds toward a target that stays.
	const auto Run = [&Settings](FBFTurnInPlace& Turn, float Yaw, float TargetYaw, float Seconds)
	{
		for (int32 Index = 0; Index < FMath::RoundToInt32(Seconds / Step); ++Index)
		{
			Yaw = StepTurnInPlace(Turn, Settings, Yaw, TargetYaw, false, Step);
		}
		return Yaw;
	};

	for (const float Side : { 1.f, -1.f })
	{
		FBFTurnInPlace Turn;
		TestEqual(TEXT("44.9 degrees off the body stays"), Run(Turn, 0.f, 44.9f * Side, 1.f), 0.f, 0.001f);
		TestFalse(TEXT("44.9 degrees off no step starts"), Turn.bPlaying);
		StepTurnInPlace(Turn, Settings, 0.f, 45.f * Side, false, Step);
		TestTrue(TEXT("45 degrees off a step starts on the near side"), Turn.bPlaying && Turn.bRight == (Side > 0.f));
	}
	FBFTurnInPlace Across;
	StepTurnInPlace(Across, Settings, 170.f, -100.f, false, Step);
	TestTrue(TEXT("The near side is found across 180 degrees"), Across.bPlaying && Across.bRight && FMath::IsNearlyEqual(Across.Angle, 90.f, 0.01f));

	TestEqual(TEXT("45 degrees take the time of 90"), GetTurnInPlaceSeconds(-45.f, Settings), 0.17f, 0.0001f);
	TestEqual(TEXT("90 degrees take 0.17 s"), GetTurnInPlaceSeconds(90.f, Settings), 0.17f, 0.0001f);
	TestEqual(TEXT("135 degrees take 0.22 s"), GetTurnInPlaceSeconds(-135.f, Settings), 0.22f, 0.0001f);
	TestEqual(TEXT("180 degrees take 0.27 s"), GetTurnInPlaceSeconds(180.f, Settings), 0.27f, 0.0001f);

	FBFTurnInPlace Quarter;
	TestEqual(TEXT("The body starts to turn after the step has started"), Run(Quarter, 0.f, 90.f, Step), 0.f, 0.001f);
	TestTrue(TEXT("0.16 s into a turn of 90 degrees the body still turns"), Run(Quarter, 0.f, 90.f, 0.16f) < 89.f);
	TestEqual(TEXT("After 0.17 s it faces the target"), StepTurnInPlace(Quarter, Settings, 84.7f, 90.f, false, Step), 90.f, 0.01f);
	TestEqual(TEXT("While the step settles the body does not turn, however far the target goes"), Run(Quarter, 90.f, -90.f, 0.62f), 90.f, 0.001f);
	TestTrue(TEXT("0.79 s after the start the step still plays"), Quarter.bPlaying);
	Run(Quarter, 90.f, -90.f, Step);
	TestFalse(TEXT("It ends after 0.8 s"), Quarter.bPlaying);
	FBFTurnInPlace Near = Quarter;
	StepTurnInPlace(Near, Settings, 90.f, 50.f, false, Step);
	TestFalse(TEXT("No step follows 40 degrees off"), Near.bPlaying);
	StepTurnInPlace(Quarter, Settings, 90.f, -90.f, false, Step);
	TestTrue(TEXT("The next step follows 180 degrees off"), Quarter.bPlaying && Quarter.bHalfTurn);

	FBFTurnInPlace Moving;
	float Yaw = 0.f;
	for (int32 Index = 0; Index <= 17; ++Index)
	{
		Yaw = StepTurnInPlace(Moving, Settings, Yaw, 60.f + Index, false, Step);
	}
	TestEqual(TEXT("The turn ends on a target that moves meanwhile"), Yaw, 77.f, 0.01f);
	FBFTurnInPlace Behind;
	Yaw = Run(Behind, 0.f, 175.f, 2.f * Step);
	const float NextYaw = StepTurnInPlace(Behind, Settings, Yaw, -170.f, false, Step);
	TestTrue(TEXT("A target that passes behind the back does not turn the step round"), Yaw > 0.f && NextYaw > Yaw);

	FBFTurnInPlace Held;
	TestEqual(TEXT("A held body does not start a step"), StepTurnInPlace(Held, Settings, 0.f, 180.f, true, Step), 0.f, 0.001f);
	TestFalse(TEXT("A held body has no step"), Held.bPlaying);
	TestEqual(TEXT("Right under the point the body stays"), StepTurnInPlace(Held, Settings, 10.f, TOptional<float>(), false, Step), 10.f, 0.001f);

	FBFTurnInPlace Shown;
	Shown.bPlaying = true;
	Shown.Angle = 60.f;
	Shown.TurnSeconds = 0.2f;
	TestEqual(TEXT("60 degrees show two thirds of the 90 degree clip"), GetTurnInPlacePoseWeight(Shown), 2.f / 3.f, 0.001f);
	Shown.bHalfTurn = true;
	TestEqual(TEXT("60 degrees show a third of the 180 degree clip"), GetTurnInPlacePoseWeight(Shown), 1.f / 3.f, 0.001f);
	TestEqual(TEXT("Without a step no clip shows"), GetTurnInPlacePoseWeight(FBFTurnInPlace()), 0.f, 0.001f);
	Shown.Seconds = 0.1f;
	TestEqual(TEXT("Halfway through the turn the root of the clip is halfway too"), GetTurnInPlaceClipTime(Shown, 0.8f, 1.f, 1.3f), 0.5f, 0.001f);
	Shown.Seconds = 0.2f;
	TestEqual(TEXT("The clip's root finishes with the body"), GetTurnInPlaceClipTime(Shown, 0.8f, 1.f, 1.3f), 1.f, 0.001f);
	Shown.Seconds = 0.8f;
	TestEqual(TEXT("The clip ends with the step"), GetTurnInPlaceClipTime(Shown, 0.8f, 1.f, 1.3f), 1.3f, 0.001f);
	return true;
}

bool FBFTurnInPlaceSprintStopRulesTest::RunTest(const FString& Parameters)
{
	using namespace BFPlayerMovementRules;
	using namespace BFTurnInPlaceTestData;

	const FBFTurnInPlaceSettings Settings = MakeSettings();
	constexpr float Step = 0.1f;
	FBFSprintStopInput Sprinting;
	Sprinting.bSprinting = true;
	Sprinting.bHasMoveInput = true;
	Sprinting.AngleOff = 180.f;
	FBFSprintStopInput Stopped;
	Stopped.bCanTurn = true;
	Stopped.AngleOff = 180.f;
	const auto After = [&](const FBFSprintStopInput& Input, int32 Steps, FBFSprintStopHold Hold = FBFSprintStopHold())
	{
		AdvanceSprintStopHold(Hold, Settings, Sprinting, Step);
		AdvanceSprintStopHold(Hold, Settings, Stopped, Step);
		for (int32 Index = 0; Index < Steps; ++Index)
		{
			AdvanceSprintStopHold(Hold, Settings, Input, Step);
		}
		return Hold;
	};

	TestTrue(TEXT("The body waits when a sprint stops"), After(Stopped, 0).SecondsLeft.IsSet());
	TestTrue(TEXT("1.2 s later it still waits"), After(Stopped, 12).SecondsLeft.IsSet());
	TestFalse(TEXT("1.3 s later it does not"), After(Stopped, 13).SecondsLeft.IsSet());
	FBFSprintStopInput Input = Stopped;
	Input.bGuarding = true;
	TestFalse(TEXT("A raised guard ends the wait"), After(Input, 1).SecondsLeft.IsSet());
	Input = Stopped;
	Input.bCanTurn = false;
	TestFalse(TEXT("An action or the end of the lock-on ends the wait"), After(Input, 1).SecondsLeft.IsSet());
	Input = Stopped;
	Input.bHasMoveInput = true;
	TestFalse(TEXT("Moving ends the wait"), After(Input, 1).SecondsLeft.IsSet());

	FBFSprintStopHold Hold;
	AdvanceSprintStopHold(Hold, Settings, Stopped, Step);
	TestFalse(TEXT("Without a sprint before it there is no wait"), Hold.SecondsLeft.IsSet());
	AdvanceSprintStopHold(Hold, Settings, Sprinting, Step);
	AdvanceSprintStopHold(Hold, Settings, Input, Step);
	TestFalse(TEXT("There is no wait while the stick still moves the player"), Hold.SecondsLeft.IsSet());
	AdvanceSprintStopHold(Hold, Settings, Stopped, Step);
	TestTrue(TEXT("The wait starts when the stick is let go after the button"), Hold.SecondsLeft.IsSet());
	Hold = FBFSprintStopHold();
	AdvanceSprintStopHold(Hold, Settings, Sprinting, Step);
	Input.AngleOff = 10.f;
	AdvanceSprintStopHold(Hold, Settings, Input, Step);
	AdvanceSprintStopHold(Hold, Settings, Stopped, Step);
	TestFalse(TEXT("A walk that turned the body back leaves no wait"), Hold.SecondsLeft.IsSet());
	return true;
}

bool FBFTurnInPlaceFeetTest::RunTest(const FString& Parameters)
{
	using namespace BFTurnInPlaceTestData;

	const FName FootBones[] = { TEXT("ball_l"), TEXT("ball_r") };
	for (const float HeadOff : { 50.f, -50.f, 90.f, -90.f, 170.f, -170.f })
	{
		FFixture Fixture(true);
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		USkeletalMeshComponent* Mesh = Fixture.Player->GetMesh();
		Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Fixture.Tick(30);
		Fixture.PutHeadOff(HeadOff);
		const int32 TurnFrames = ToFrames(BFPlayerMovementRules::GetTurnInPlaceSeconds(HeadOff, Fixture.GetSettings().GetTurnInPlaceSettings())) + 1;
		// One foot stands while the other steps, so the slower one should not move.
		double Slid = 0.0;
		double Stepped = 0.0;
		for (int32 Frame = 0; Frame < TurnFrames; ++Frame)
		{
			const FVector Before[] = { Mesh->GetBoneLocation(FootBones[0]), Mesh->GetBoneLocation(FootBones[1]) };
			Fixture.Tick();
			const double Left = FVector::Dist2D(Before[0], Mesh->GetBoneLocation(FootBones[0]));
			const double Right = FVector::Dist2D(Before[1], Mesh->GetBoneLocation(FootBones[1]));
			Slid += FMath::Min(Left, Right);
			Stepped += FMath::Max(Left, Right);
		}
		constexpr double MaxSlid = 12.0;
		const FString Values = FString::Printf(TEXT("While the body turns %.0f degrees the standing foot stays (slid %.1f cm, the other stepped %.1f cm)"), HeadOff, Slid, Stepped);
		AddInfo(Values);
		TestTrue(Values, Slid <= MaxSlid && Stepped > MaxSlid);
	}
	return true;
}

bool FBFTurnInPlaceStandingTest::RunTest(const FString& Parameters)
{
	using namespace BFTurnInPlaceTestData;

	{
		FFixture Fixture(false);
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.PutHeadOff(40.f);
		Fixture.Tick(10);
		TestTrue(TEXT("With the rule off the body turns with the point"), Fixture.GetBodyOff() <= SameYaw && !Fixture.IsTurning());
	}

	for (const float Side : { 1.f, -1.f })
	{
		FFixture Fixture(true);
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		const UBFPlayerMovementSettings& Settings = Fixture.GetSettings();
		const UBFPlayerAnimInstance* Anim = Cast<UBFPlayerAnimInstance>(Fixture.Player->GetMesh()->GetAnimInstance());
		if (!TestNotNull(TEXT("The player has its anim instance"), Anim))
		{
			return false;
		}

		const float StartYaw = Fixture.GetYaw();
		Fixture.PutHeadOff(40.f * Side);
		Fixture.Tick(60);
		TestEqual(TEXT("40 degrees off the standing body stays"), Fixture.GetYaw(), StartYaw, 0.01f);

		Fixture.PutHeadOff(50.f * Side);
		Fixture.Tick(1);
		TestTrue(TEXT("50 degrees off a step starts"), Fixture.IsTurning() && Fixture.Player->GetTurnInPlace().bRight == (Side > 0.f));
		Fixture.Tick(ToFrames(Settings.QuarterTurnSeconds));
		TestTrue(TEXT("The body faces the head after the time of a quarter turn"), Fixture.GetBodyOff() <= SameYaw);
		TestEqual(TEXT("The pose shows the share of the clip"), Anim->TurnInPlaceWeight, 50.f / 90.f, 0.02f);

		Fixture.PutHeadOff(180.f);
		const float StepYaw = Fixture.GetYaw();
		Fixture.Tick(ToFrames(Settings.TurnInPlaceClipSeconds) - ToFrames(Settings.QuarterTurnSeconds) - SpareFrames);
		TestEqual(TEXT("No other turn starts before the step ends"), Fixture.GetYaw(), StepYaw, 0.01f);
		Fixture.Tick(2 * SpareFrames);
		TestTrue(TEXT("The next one starts right after"), Fixture.IsTurning() && Fixture.Player->GetTurnInPlace().bHalfTurn && GetOff(Fixture.GetYaw(), StepYaw) > 1.f);

		Fixture.Player->GetLockOn()->ToggleLockOn();
		Fixture.Tick(1);
		const float FreeYaw = Fixture.GetYaw();
		Fixture.Tick(30);
		TestTrue(TEXT("Without the lock-on the turn stops where it is"), !Fixture.IsTurning() && GetOff(Fixture.GetYaw(), FreeYaw) <= SameYaw);
		TestEqual(TEXT("The step leaves the pose"), Anim->TurnInPlaceWeight, 0.f, 0.001f);
	}
	return true;
}

bool FBFTurnInPlaceActionsTest::RunTest(const FString& Parameters)
{
	using namespace BFTurnInPlaceTestData;

	constexpr int32 FramesIntoTurn = 4;
	{
		FFixture Fixture(true);
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		Fixture.PutHeadOff(170.f);
		Fixture.Tick(FramesIntoTurn);
		TestTrue(TEXT("The body turns when the stick moves"), Fixture.IsTurning());
		const FVector Before = Fixture.Player->GetActorLocation();
		Fixture.Player->GetController()->SetControlRotation(FRotator(0.f, Fixture.GetHeadYaw(), 0.f));
		Fixture.Walk(FVector2D(1.f, 0.f), 30);
		TestTrue(TEXT("Moving ends the step and the body looks at the head"), !Fixture.IsTurning() && Fixture.GetBodyOff() <= 1.f);
		TestTrue(TEXT("The player moves at once"), FVector::Dist2D(Before, Fixture.Player->GetActorLocation()) > 100.0);
	}
	for (const bool bIntoTurn : { true, false })
	{
		FFixture Fixture(true);
		if (!Fixture.Spawn(*this))
		{
			return false;
		}
		const UBFPlayerAnimInstance* Anim = Cast<UBFPlayerAnimInstance>(Fixture.Player->GetMesh()->GetAnimInstance());
		Fixture.PutHeadOff(170.f);
		if (bIntoTurn)
		{
			Fixture.Tick(FramesIntoTurn);
		}
		Fixture.Player->InputTagPressed(BFGameplayTags::InputTag_Guard);
		Fixture.Tick(3);
		TestTrue(TEXT("The guard rises during the turn and the turn goes on"), Fixture.Has(BFGameplayTags::State_Guard) && Fixture.IsTurning());
		TestTrue(TEXT("The legs step under the guard"), Anim && Anim->bGuardRaised && Anim->TurnInPlaceWeight > 0.9f);
		Fixture.Tick(ToFrames(Fixture.GetSettings().HalfTurnSeconds));
		TestTrue(TEXT("The guard faces the head after the time of a half turn"), Fixture.Has(BFGameplayTags::State_Guard) && Fixture.GetBodyOff() <= SameYaw);
	}

	struct FAttackCase
	{
		float HeadOff;
		int32 FramesBefore;
	};
	for (const FAttackCase& Case : { FAttackCase{ 170.f, 0 }, FAttackCase{ 170.f, FramesIntoTurn }, FAttackCase{ 44.f, 60 } })
	{
		TMap<bool, FVector> Moves;
		for (const bool bStepTurnOn : { true, false })
		{
			FFixture Fixture(bStepTurnOn);
			if (!Fixture.Spawn(*this))
			{
				return false;
			}
			const float HeadYaw = Fixture.GetYaw() + Case.HeadOff;
			Fixture.PutHead(HeadYaw);
			Fixture.Tick(Case.FramesBefore);
			const float OffBefore = Fixture.GetBodyOff();
			const FVector Before = Fixture.Player->GetActorLocation();
			Fixture.Press(BFGameplayTags::InputTag_Attack_Light);
			constexpr int32 AttackFrames = 40;
			for (int32 Frame = 0; Frame < AttackFrames; ++Frame)
			{
				Fixture.Tick();
				Fixture.PutHead(HeadYaw);
			}
			TestTrue(TEXT("The attack runs and no step does"), Fixture.Has(BFGameplayTags::State_Attack) && !Fixture.IsTurning());
			TestTrue(FString::Printf(TEXT("The attack turns from %.1f to the head (%.2f off)"), OffBefore, Fixture.GetBodyOff()), Fixture.GetBodyOff() <= SameYaw);
			Moves.Add(bStepTurnOn, Fixture.Player->GetActorLocation() - Before);
		}
		const FString Values = FString::Printf(TEXT("An attack with the head %.0f degrees off for %d frames goes the way it goes with the rule off (%s, %s, %.1f cm apart)"), Case.HeadOff, Case.FramesBefore,
			*Moves[true].ToCompactString(), *Moves[false].ToCompactString(), FVector::Dist2D(Moves[true], Moves[false]));
		AddInfo(Values);
		TestTrue(Values, FVector::Dist2D(Moves[true], Moves[false]) <= 10.0);
	}
	return true;
}

bool FBFTurnInPlaceSprintStopTest::RunTest(const FString& Parameters)
{
	using namespace BFTurnInPlaceTestData;

	enum class EAfter : uint8 { Nothing, Guard, Attack };
	for (const EAfter After : { EAfter::Nothing, EAfter::Guard, EAfter::Attack })
	{
		FFixture Fixture(true);
		if (!Fixture.Spawn(*this) || !TestTrue(TEXT("The player sprints away from the head"), Fixture.SprintAway()))
		{
			return false;
		}
		const UBFPlayerMovementSettings& Settings = Fixture.GetSettings();
		const float SprintYaw = Fixture.GetYaw();
		Fixture.StopSprint();
		constexpr int32 BrakingFrames = 20;
		Fixture.Tick(BrakingFrames);
		TestTrue(TEXT("The body keeps the way it ran"), GetOff(Fixture.GetYaw(), SprintYaw) <= SameYaw);
		if (After == EAfter::Guard)
		{
			Fixture.Player->InputTagPressed(BFGameplayTags::InputTag_Guard);
			Fixture.Tick(ToFrames(Settings.HalfTurnSeconds) + SpareFrames);
			TestTrue(TEXT("A guard turns to the head without the wait"), Fixture.Has(BFGameplayTags::State_Guard) && Fixture.GetBodyOff() <= SameYaw);
			continue;
		}
		if (After == EAfter::Attack)
		{
			Fixture.Press(BFGameplayTags::InputTag_Attack_Light);
			Fixture.Tick(21);
			TestTrue(TEXT("An attack turns to the head without the wait"), Fixture.Has(BFGameplayTags::State_Attack) && Fixture.GetBodyOff() <= 1.f);
			continue;
		}
		Fixture.Tick(ToFrames(Settings.SprintStopTurnDelaySeconds) - BrakingFrames - SpareFrames);
		TestTrue(TEXT("The body waits until 1.3 s after the sprint stopped"), !Fixture.IsTurning() && GetOff(Fixture.GetYaw(), SprintYaw) <= SameYaw);
		Fixture.Tick(2 * SpareFrames);
		TestTrue(TEXT("Then the step starts"), Fixture.IsTurning());
		Fixture.Tick(ToFrames(Settings.HalfTurnSeconds));
		TestTrue(TEXT("The body faces the head"), Fixture.GetBodyOff() <= SameYaw);
	}
	return true;
}

bool FBFTurnInPlaceDodgesTest::RunTest(const FString& Parameters)
{
	using namespace BFTurnInPlaceTestData;

	enum class EBefore : uint8 { Standing, Turning, Guard, Sprint, SprintStop, Attack, AttackAsHeadMoves, SmallBlow, Knockdown, Faceplant };
	struct FCase
	{
		const TCHAR* Name;
		EBefore Before;
		// Where the head goes from the front of the body before the rest. A sprint starts from the front.
		float HeadOff;
		int32 Frames;
		bool bRoll;
	};
	const FCase Cases[] = {
		{ TEXT("A backstep with the body 40 degrees off"), EBefore::Standing, 40.f, 20, false },
		{ TEXT("A roll with the body 40 degrees off"), EBefore::Standing, 40.f, 20, true },
		{ TEXT("A backstep during a step"), EBefore::Turning, 170.f, 5, false },
		{ TEXT("A roll during a step"), EBefore::Turning, 170.f, 5, true },
		{ TEXT("A backstep out of a guard"), EBefore::Guard, 40.f, 20, false },
		{ TEXT("A roll out of a guard"), EBefore::Guard, 40.f, 20, true },
		{ TEXT("A roll out of a sprint"), EBefore::Sprint, 0.f, 0, true },
		{ TEXT("A backstep just after a sprint"), EBefore::SprintStop, 0.f, 3, false },
		{ TEXT("A backstep during the wait after a sprint"), EBefore::SprintStop, 0.f, 40, false },
		{ TEXT("A roll during the wait after a sprint"), EBefore::SprintStop, 0.f, 40, true },
		{ TEXT("A backstep out of an attack"), EBefore::Attack, 40.f, 20, false },
		{ TEXT("A roll out of an attack"), EBefore::Attack, 40.f, 20, true },
		{ TEXT("A backstep out of an attack during which the head moves"), EBefore::AttackAsHeadMoves, 40.f, 20, false },
		{ TEXT("A backstep out of a small blow"), EBefore::SmallBlow, 40.f, 20, false },
		{ TEXT("A roll out of a small blow"), EBefore::SmallBlow, 40.f, 20, true },
		{ TEXT("A backstep while getting up from a knockdown"), EBefore::Knockdown, 40.f, 20, false },
		{ TEXT("A roll while getting up from a knockdown"), EBefore::Knockdown, 40.f, 20, true },
		{ TEXT("A backstep while getting up from a faceplant"), EBefore::Faceplant, 40.f, 20, false },
		{ TEXT("A roll while getting up from a faceplant"), EBefore::Faceplant, 40.f, 20, true },
	};
	for (const FCase& Case : Cases)
	{
		TMap<bool, FVector> Moves;
		float BodyOff = 0.f;
		for (const bool bStepTurnOn : { true, false })
		{
			FFixture Fixture(bStepTurnOn);
			if (!Fixture.Spawn(*this))
			{
				return false;
			}
			ABFPlayerCharacter* Player = Fixture.Player;
			float HeadYaw = Fixture.GetYaw() + Case.HeadOff;
			Fixture.PutHead(HeadYaw);
			// The head keeps its direction from the player, wherever an attack or a fall takes the player.
			const auto Follow = [&Fixture, &HeadYaw](int32 Frames)
			{
				for (int32 Frame = 0; Frame < Frames; ++Frame)
				{
					Fixture.Tick();
					Fixture.PutHead(HeadYaw);
				}
			};
			const auto FollowUntilDodgeWindow = [&](const FGameplayTag& State)
			{
				constexpr int32 MaxFrames = 400;
				for (int32 Frame = 0; Frame < MaxFrames && !Fixture.Has(BFGameplayTags::State_CancelWindow_Dodge); ++Frame)
				{
					Follow(1);
				}
				TestTrue(FString::Printf(TEXT("%s: the action can be dodged out of"), Case.Name), Fixture.Has(State) && Fixture.Has(BFGameplayTags::State_CancelWindow_Dodge));
			};

			if (Case.Before == EBefore::Guard)
			{
				Player->InputTagPressed(BFGameplayTags::InputTag_Guard);
			}
			if (Case.Before == EBefore::Sprint || Case.Before == EBefore::SprintStop)
			{
				TestTrue(FString::Printf(TEXT("%s: the player sprints"), Case.Name), Fixture.SprintAway());
				Player->InputTagReleased(BFGameplayTags::InputTag_Dodge);
				if (Case.Before == EBefore::SprintStop)
				{
					Player->ApplyMoveInput(FVector2D::ZeroVector);
				}
			}
			Follow(Case.Frames);
			if (bStepTurnOn)
			{
				BodyOff = Fixture.GetBodyOff();
			}
			if (Case.Before == EBefore::Attack || Case.Before == EBefore::AttackAsHeadMoves)
			{
				Fixture.Press(BFGameplayTags::InputTag_Attack_Light);
				if (Case.Before == EBefore::AttackAsHeadMoves)
				{
					Follow(5);
					HeadYaw += 120.f;
				}
				FollowUntilDodgeWindow(BFGameplayTags::State_Attack);
			}
			if (Case.Before == EBefore::SmallBlow || Case.Before == EBefore::Knockdown || Case.Before == EBefore::Faceplant)
			{
				UBFAttackDefinition* Attack = NewObject<UBFAttackDefinition>();
				Attack->HitGrade = Case.Before == EBefore::SmallBlow ? EBFHitGrade::SmallBlow : Case.Before == EBefore::Knockdown ? EBFHitGrade::LargeBlow : EBFHitGrade::Faceplant;
				FGameplayEventData Hit;
				Hit.Instigator = Fixture.Target;
				Hit.Target = Player;
				Hit.ContextHandle = Player->GetBFAbilitySystemComponent()->MakeEffectContext();
				Hit.ContextHandle.AddSourceObject(Attack);
				Player->GetBFAbilitySystemComponent()->HandleGameplayEvent(BFGameplayTags::Event_Damaged, &Hit);
				FollowUntilDodgeWindow(BFGameplayTags::State_HitReact);
			}

			Player->GetController()->SetControlRotation(FRotator(0.f, HeadYaw, 0.f));
			const FVector2D Stick = Case.Before == EBefore::Sprint ? FVector2D(0.f, -1.f) : FVector2D(1.f, 0.f);
			Player->ApplyMoveInput(Case.bRoll ? Stick : FVector2D::ZeroVector);
			const FVector Before = Player->GetActorLocation();
			Fixture.Press(BFGameplayTags::InputTag_Dodge);
			Player->ApplyMoveInput(FVector2D::ZeroVector);
			Fixture.Tick();
			TestTrue(FString::Printf(TEXT("%s: the dodge starts"), Case.Name), Fixture.Has(BFGameplayTags::State_Dodge));
			for (int32 Frame = 0; Frame < 240 && Fixture.Has(BFGameplayTags::State_Dodge); ++Frame)
			{
				Fixture.Tick();
			}
			Moves.Add(bStepTurnOn, Player->GetActorLocation() - Before);
		}
		const FString Values = FString::Printf(TEXT("%s goes the way it goes with the rule off (%s, %s, %.1f cm apart, body %.1f off)"), Case.Name, *Moves[true].ToCompactString(),
			*Moves[false].ToCompactString(), FVector::Dist2D(Moves[true], Moves[false]), BodyOff);
		AddInfo(Values);
		TestTrue(Values, Moves[false].Size2D() > 100.0 && FVector::Dist2D(Moves[true], Moves[false]) <= 10.0);
		TestTrue(FString::Printf(TEXT("%s: the body is off the head"), Case.Name), BodyOff > 30.f);
	}
	return true;
}

#endif
