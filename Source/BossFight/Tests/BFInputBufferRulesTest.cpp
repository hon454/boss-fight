#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/BFGameplayTags.h"
#include "Input/BFInputBuffer.h"
#include "Input/BFInputBufferRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFInputBufferDecisionTest, "BossFight.InputBuffer.Rules.Decision",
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

	const FGameplayTag MoveWindow = BFGameplayTags::State_CancelWindow_Move;
	const FGameplayTagContainer InMoveWindow = Tags({ BFGameplayTags::State_Attack, MoveWindow });
	const FGameplayTagContainer InDodgeWindow = Tags({ BFGameplayTags::State_Attack, BFGameplayTags::State_CancelWindow_Dodge });
	TestTrue(TEXT("Move input inside the move cancel window ends the action"), BFInputBufferRules::ShouldMoveInputEndAction(true, InMoveWindow, MoveWindow, false));
	TestFalse(TEXT("The dodge cancel window does not let move input end the action"), BFInputBufferRules::ShouldMoveInputEndAction(true, InDodgeWindow, MoveWindow, false));
	TestFalse(TEXT("A queued follow-up (chain drink) runs before move input ends the action"), BFInputBufferRules::ShouldMoveInputEndAction(true, InMoveWindow, MoveWindow, true));

	const FGameplayTag Flask = BFGameplayTags::InputTag_Flask;
	FBFInputBuffer Buffer;
	Buffer.Store(Flask, 0.0);
	TestFalse(TEXT("A Flask press that will expire is not a follow-up"), BFInputBufferRules::IsHeldForCancelWindow(Buffer.GetStored(), Flask));
	Buffer.Store(Flask, 0.0, Tags({ BFGameplayTags::State_Recovering }));
	TestTrue(TEXT("A Flask press waiting for its cancel window is a follow-up"), BFInputBufferRules::IsHeldForCancelWindow(Buffer.GetStored(), Flask));

	TestFalse(TEXT("Release of another input is not consumed"), Buffer.MarkReleased(BFGameplayTags::InputTag_Attack_Light));
	TestTrue(TEXT("Release of another input leaves the stored one"), Buffer.GetStored().IsSet() && Buffer.GetStored()->InputTag.MatchesTagExact(Flask) && !Buffer.GetStored()->bReleased);
	TestTrue(TEXT("Release of the stored input is consumed"), Buffer.MarkReleased(Flask));
	Buffer.Store(Flask, 1.0);
	TestTrue(TEXT("A new press clears the release mark"), Buffer.GetStored().IsSet() && !Buffer.GetStored()->bReleased);
	return true;
}

#endif
