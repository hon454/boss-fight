#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "Input/BFInputBuffer.h"
#include "Input/BFInputBufferRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferDecisionTest, "BossFight.InputBuffer.Rules.Decision",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferExpiryTest, "BossFight.InputBuffer.Rules.Expiry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferMoveCancelTest, "BossFight.InputBuffer.Rules.MoveCancel",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferSlotTest, "BossFight.InputBuffer.Rules.Slot",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferDodgeInputWindowTest, "BossFight.InputBuffer.Rules.DodgeInputWindow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFInputBufferRulesTestData
{
	FBFInputCancelPolicy DodgePolicy()
	{
		FBFInputCancelPolicy Policy;
		Policy.BlockingTags.AddTag(BFGameplayTags::State_Attack);
		Policy.BlockingTags.AddTag(BFGameplayTags::State_Dodge);
		Policy.CancelWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Dodge);
		Policy.InputWindowTags.AddTag(BFGameplayTags::State_InputWindow_Dodge);
		return Policy;
	}

	FBFInputCancelPolicy LightAttackPolicy()
	{
		FBFInputCancelPolicy Policy;
		Policy.BlockingTags.AddTag(BFGameplayTags::State_Attack);
		Policy.BlockingTags.AddTag(BFGameplayTags::State_Dodge);
		Policy.CancelWindowTags.AddTag(BFGameplayTags::State_CancelWindow_Attack);
		return Policy;
	}

	FGameplayTagContainer Tags(std::initializer_list<FGameplayTag> InTags)
	{
		FGameplayTagContainer Container;
		for (const FGameplayTag& Tag : InTags)
		{
			Container.AddTag(Tag);
		}
		return Container;
	}

	const TCHAR* DecisionName(EBFBufferedInputDecision Decision)
	{
		switch (Decision)
		{
		case EBFBufferedInputDecision::Execute: return TEXT("Execute");
		case EBFBufferedInputDecision::Hold: return TEXT("Hold");
		case EBFBufferedInputDecision::Drop: return TEXT("Drop");
		case EBFBufferedInputDecision::Expire: return TEXT("Expire");
		}
		return TEXT("Unknown");
	}
}

bool FBFInputBufferDecisionTest::RunTest(const FString& Parameters)
{
	using namespace BFInputBufferRulesTestData;

	const FBFInputCancelPolicy Policy = DodgePolicy();
	auto Expect = [this, &Policy](const TCHAR* What, const FGameplayTagContainer& Owned, bool bCanPayCost, EBFBufferedInputDecision Expected)
	{
		TestEqual(What, DecisionName(BFInputBufferRules::DecideInput(Owned, Policy, bCanPayCost)), DecisionName(Expected));
	};

	Expect(TEXT("Idle executes"), FGameplayTagContainer(), true, EBFBufferedInputDecision::Execute);
	Expect(TEXT("During a dodge holds"), Tags({ BFGameplayTags::State_Dodge }), true, EBFBufferedInputDecision::Hold);
	Expect(TEXT("During an attack before the cancel window holds"), Tags({ BFGameplayTags::State_Attack }), true, EBFBufferedInputDecision::Hold);
	Expect(TEXT("During an attack inside the dodge cancel window executes"), Tags({ BFGameplayTags::State_Attack, BFGameplayTags::State_CancelWindow_Dodge }), true, EBFBufferedInputDecision::Execute);
	Expect(TEXT("Another target's cancel window does not open the dodge"), Tags({ BFGameplayTags::State_Attack, BFGameplayTags::State_CancelWindow_Move }), true, EBFBufferedInputDecision::Hold);
	Expect(TEXT("Unrelated state tags do not block"), Tags({ BFGameplayTags::State_Sprint, BFGameplayTags::State_LockOn }), true, EBFBufferedInputDecision::Execute);
	Expect(TEXT("An unpayable cost drops when idle"), FGameplayTagContainer(), false, EBFBufferedInputDecision::Drop);
	Expect(TEXT("An unpayable cost drops when blocked"), Tags({ BFGameplayTags::State_Dodge }), false, EBFBufferedInputDecision::Drop);

	const FBFInputCancelPolicy Passthrough;
	TestFalse(TEXT("A policy without blocking tags is not buffered"), Passthrough.IsBuffered());
	TestTrue(TEXT("The dodge policy is buffered"), Policy.IsBuffered());
	TestFalse(TEXT("A policy without blocking tags never blocks"), BFInputBufferRules::IsBlocked(Tags({ BFGameplayTags::State_Attack, BFGameplayTags::State_Dodge }), Passthrough));
	return true;
}

bool FBFInputBufferExpiryTest::RunTest(const FString& Parameters)
{
	const double Valid = 0.35;
	const double CancelWindowOpens = 10.0;

	TestFalse(TEXT("Input pressed valid - 0.05 s before the window opens is still held"), BFInputBufferRules::IsExpired(CancelWindowOpens - (Valid - 0.05), CancelWindowOpens, Valid));
	TestTrue(TEXT("Input pressed valid + 0.1 s before the window opens has expired"), BFInputBufferRules::IsExpired(CancelWindowOpens - (Valid + 0.1), CancelWindowOpens, Valid));
	TestFalse(TEXT("Input pressed in the same frame is held"), BFInputBufferRules::IsExpired(CancelWindowOpens, CancelWindowOpens, Valid));
	TestFalse(TEXT("A zero valid time still holds within the same frame"), BFInputBufferRules::IsExpired(CancelWindowOpens, CancelWindowOpens, 0.0));
	TestTrue(TEXT("A zero valid time expires on the next frame"), BFInputBufferRules::IsExpired(CancelWindowOpens, CancelWindowOpens + 1.0 / 60.0, 0.0));
	return true;
}

bool FBFInputBufferMoveCancelTest::RunTest(const FString& Parameters)
{
	using namespace BFInputBufferRulesTestData;

	const FGameplayTag MoveWindow = BFGameplayTags::State_CancelWindow_Move;
	const FGameplayTagContainer Attacking = Tags({ BFGameplayTags::State_Attack });
	const FGameplayTagContainer InMoveWindow = Tags({ BFGameplayTags::State_Attack, MoveWindow });
	const FGameplayTagContainer InDodgeWindow = Tags({ BFGameplayTags::State_Attack, BFGameplayTags::State_CancelWindow_Dodge });

	TestTrue(TEXT("Move input inside the move cancel window ends the action"), BFInputBufferRules::ShouldMoveInputEndAction(true, InMoveWindow, MoveWindow, false));
	TestFalse(TEXT("No move input lets the action play out"), BFInputBufferRules::ShouldMoveInputEndAction(false, InMoveWindow, MoveWindow, false));
	TestFalse(TEXT("Move input before the move cancel window does not end the action"), BFInputBufferRules::ShouldMoveInputEndAction(true, Attacking, MoveWindow, false));
	TestFalse(TEXT("The dodge cancel window does not let move input end the action"), BFInputBufferRules::ShouldMoveInputEndAction(true, InDodgeWindow, MoveWindow, false));
	TestFalse(TEXT("An invalid window tag never ends the action"), BFInputBufferRules::ShouldMoveInputEndAction(true, InMoveWindow, FGameplayTag(), false));
	TestFalse(TEXT("A queued follow-up (chain drink) runs before move input ends the action"), BFInputBufferRules::ShouldMoveInputEndAction(true, InMoveWindow, MoveWindow, true));

	FGameplayTagContainer Recovering;
	Recovering.AddTag(BFGameplayTags::State_Recovering);
	FBFInputBuffer Buffer;
	TestFalse(TEXT("An empty buffer holds no follow-up"), BFInputBufferRules::IsHeldForCancelWindow(Buffer.GetStored(), BFGameplayTags::InputTag_Flask));
	Buffer.Store(BFGameplayTags::InputTag_Flask, 0.0);
	TestFalse(TEXT("A Flask press that will expire is not a follow-up"), BFInputBufferRules::IsHeldForCancelWindow(Buffer.GetStored(), BFGameplayTags::InputTag_Flask));
	Buffer.Store(BFGameplayTags::InputTag_Flask, 0.0, Recovering);
	TestTrue(TEXT("A Flask press waiting for its cancel window is a follow-up"), BFInputBufferRules::IsHeldForCancelWindow(Buffer.GetStored(), BFGameplayTags::InputTag_Flask));
	TestFalse(TEXT("Another input is not a Flask follow-up"), BFInputBufferRules::IsHeldForCancelWindow(Buffer.GetStored(), BFGameplayTags::InputTag_Dodge_DodgeRoll));
	return true;
}

bool FBFInputBufferSlotTest::RunTest(const FString& Parameters)
{
	const FGameplayTag Light = BFGameplayTags::InputTag_Attack_Light;
	const FGameplayTag Roll = BFGameplayTags::InputTag_Dodge_DodgeRoll;

	FBFInputBuffer Buffer;
	TestFalse(TEXT("A new buffer is empty"), Buffer.GetStored().IsSet());
	TestFalse(TEXT("Release on an empty buffer is not consumed"), Buffer.MarkReleased(Light));

	Buffer.Store(Light, 1.0);
	Buffer.Store(Roll, 1.2);
	if (!TestTrue(TEXT("The buffer keeps one input"), Buffer.GetStored().IsSet()))
	{
		return false;
	}
	TestTrue(TEXT("The last input replaces the stored one"), Buffer.GetStored()->InputTag.MatchesTagExact(Roll));
	TestEqual(TEXT("The press time is the last input's"), Buffer.GetStored()->PressedSeconds, 1.2);

	TestFalse(TEXT("Release of another input is not consumed"), Buffer.MarkReleased(Light));
	TestTrue(TEXT("Release of the stored input is consumed"), Buffer.MarkReleased(Roll));
	TestFalse(TEXT("A second release is not consumed"), Buffer.MarkReleased(Roll));
	TestTrue(TEXT("The stored input remembers the release"), Buffer.GetStored()->bReleased);

	Buffer.Store(Roll, 1.3);
	TestFalse(TEXT("A new press clears the release mark"), Buffer.GetStored()->bReleased);

	const TOptional<FBFBufferedInput> Taken = Buffer.Take();
	TestTrue(TEXT("Take returns the stored input"), Taken.IsSet() && Taken->InputTag.MatchesTagExact(Roll));
	TestFalse(TEXT("Take empties the buffer"), Buffer.GetStored().IsSet());

	Buffer.Store(Light, 2.0);
	Buffer.Clear();
	TestFalse(TEXT("Clear empties the buffer"), Buffer.GetStored().IsSet());
	return true;
}

bool FBFInputBufferDodgeInputWindowTest::RunTest(const FString& Parameters)
{
	using namespace BFInputBufferRulesTestData;

	const double Valid = 0.35;
	const double Pressed = 10.0;
	const double LongAfter = Pressed + 0.6;
	const FBFInputCancelPolicy Dodge = DodgePolicy();
	const FBFInputCancelPolicy Light = LightAttackPolicy();
	const FGameplayTagContainer InWindow = Tags({ BFGameplayTags::State_Attack, BFGameplayTags::State_InputWindow_Dodge });
	const FGameplayTagContainer Attacking = Tags({ BFGameplayTags::State_Attack });
	const FGameplayTagContainer DodgeCancelOpen = Tags({ BFGameplayTags::State_Attack, BFGameplayTags::State_CancelWindow_Dodge });
	const FGameplayTagContainer Dodging = Tags({ BFGameplayTags::State_Dodge });
	const FGameplayTagContainer Idle;

	const FGameplayTagContainer WindowWait = BFInputBufferRules::GetNoExpiryWhileTags(InWindow, Dodge);
	TestTrue(TEXT("A dodge pressed inside the input window waits while the attack goes on"), WindowWait.HasTagExact(BFGameplayTags::State_Attack));
	TestEqual(TEXT("It waits only on the blocking state it was pressed in"), WindowWait.Num(), 1);
	TestTrue(TEXT("A dodge pressed outside the input window follows the valid time"), BFInputBufferRules::GetNoExpiryWhileTags(Attacking, Dodge).IsEmpty());
	TestTrue(TEXT("A light attack pressed inside the dodge input window follows the valid time"), BFInputBufferRules::GetNoExpiryWhileTags(InWindow, Light).IsEmpty());
	TestTrue(TEXT("A dodge pressed during a dodge follows the valid time"), BFInputBufferRules::GetNoExpiryWhileTags(Dodging, Dodge).IsEmpty());
	TestTrue(TEXT("A dodge pressed when it is not blocked does not wait"), BFInputBufferRules::GetNoExpiryWhileTags(Tags({ BFGameplayTags::State_InputWindow_Dodge }), Dodge).IsEmpty());

	FBFBufferedInput Waiting;
	Waiting.InputTag = BFGameplayTags::InputTag_Dodge_DodgeRoll;
	Waiting.PressedSeconds = Pressed;
	Waiting.NoExpiryWhileTags = WindowWait;

	FBFBufferedInput Timed = Waiting;
	Timed.NoExpiryWhileTags.Reset();

	auto Decide = [&](const FGameplayTagContainer& Owned, const FBFInputCancelPolicy& Policy, bool bCanPayCost, const FBFBufferedInput& Input, double Now)
	{
		return DecisionName(BFInputBufferRules::DecideStoredInput(Owned, Policy, bCanPayCost, Input, Now, Valid));
	};

	TestEqual(TEXT("A waiting dodge is held past the valid time while the attack goes on"), Decide(Attacking, Dodge, true, Waiting, LongAfter), DecisionName(EBFBufferedInputDecision::Hold));
	TestEqual(TEXT("A waiting dodge is held after the input window closes"), Decide(Attacking, Dodge, true, Waiting, Pressed + 1.0), DecisionName(EBFBufferedInputDecision::Hold));
	TestEqual(TEXT("A waiting dodge runs when the dodge Cancel Window opens"), Decide(DodgeCancelOpen, Dodge, true, Waiting, LongAfter), DecisionName(EBFBufferedInputDecision::Execute));
	TestEqual(TEXT("A waiting dodge is dropped when its cost cannot be paid in the frame it would run"), Decide(DodgeCancelOpen, Dodge, false, Waiting, LongAfter), DecisionName(EBFBufferedInputDecision::Drop));
	TestEqual(TEXT("A waiting dodge is dropped when its cost cannot be paid while held"), Decide(Attacking, Dodge, false, Waiting, LongAfter), DecisionName(EBFBufferedInputDecision::Drop));
	TestEqual(TEXT("A waiting dodge runs in the frame the attack ends without a dodge Cancel Window"), Decide(Idle, Dodge, true, Waiting, LongAfter), DecisionName(EBFBufferedInputDecision::Execute));
	TestEqual(TEXT("A dodge pressed outside the window still expires"), Decide(Attacking, Dodge, true, Timed, LongAfter), DecisionName(EBFBufferedInputDecision::Expire));
	TestEqual(TEXT("A dodge pressed outside the window still runs inside the valid time"), Decide(DodgeCancelOpen, Dodge, true, Timed, Pressed + Valid - 0.05), DecisionName(EBFBufferedInputDecision::Execute));

	TestTrue(TEXT("The wait stays while the attack goes on"), BFInputBufferRules::KeepNoExpiryWhileTags(Attacking, Dodge, Waiting).HasTagExact(BFGameplayTags::State_Attack));
	TestTrue(TEXT("The wait stays in the frame the dodge Cancel Window opens"), !BFInputBufferRules::KeepNoExpiryWhileTags(DodgeCancelOpen, Dodge, Waiting).IsEmpty());
	TestTrue(TEXT("The wait stays in the frame the attack ends and nothing blocks"), !BFInputBufferRules::KeepNoExpiryWhileTags(Idle, Dodge, Waiting).IsEmpty());
	TestTrue(TEXT("The wait ends when the attack ends and another state blocks"), BFInputBufferRules::KeepNoExpiryWhileTags(Dodging, Dodge, Waiting).IsEmpty());
	TestTrue(TEXT("A timed input never starts to wait"), BFInputBufferRules::KeepNoExpiryWhileTags(InWindow, Dodge, Timed).IsEmpty());

	FBFBufferedInput Lost = Waiting;
	Lost.NoExpiryWhileTags = BFInputBufferRules::KeepNoExpiryWhileTags(Dodging, Dodge, Waiting);
	TestEqual(TEXT("After the wait ends the dodge expires on the time counted from its press"), Decide(Dodging, Dodge, true, Lost, LongAfter), DecisionName(EBFBufferedInputDecision::Expire));
	TestEqual(TEXT("After the wait ends the dodge is still held inside its valid time"), Decide(Dodging, Dodge, true, Lost, Pressed + 0.2), DecisionName(EBFBufferedInputDecision::Hold));

	FBFInputBuffer Buffer;
	Buffer.Store(BFGameplayTags::InputTag_Dodge_DodgeRoll, Pressed, WindowWait);
	Buffer.Store(BFGameplayTags::InputTag_Attack_Light, Pressed + 0.1, BFInputBufferRules::GetNoExpiryWhileTags(InWindow, Light));
	if (TestTrue(TEXT("The buffer keeps one input inside the window"), Buffer.GetStored().IsSet()))
	{
		TestTrue(TEXT("A light attack replaces the waiting dodge"), Buffer.GetStored()->InputTag.MatchesTagExact(BFGameplayTags::InputTag_Attack_Light));
		TestFalse(TEXT("The light attack that replaced it follows the valid time"), Buffer.GetStored()->WaitsForCancelWindow());
		TestEqual(TEXT("The light attack expires on its own valid time"), Decide(Attacking, Light, true, *Buffer.GetStored(), Pressed + 0.1 + Valid + 0.05), DecisionName(EBFBufferedInputDecision::Expire));
	}
	return true;
}

#endif
