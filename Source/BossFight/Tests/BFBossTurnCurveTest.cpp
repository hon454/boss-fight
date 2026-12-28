#include "Misc/AutomationTest.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Boss/BFBossTurnCurve.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FBFBossTurnCurveTest, "BossFight.Dragon.Locomotion.TurnCurve",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

namespace BFBossTurnCurveTestData
{
	constexpr float Start = 0.5f;
	constexpr float Lock = 4.f;
	const FFloatInterval Skipped(2.f, 3.f);

	// Swings at 1.0-1.5 s and at 2.2-2.8 s, the second inside the part that a jump skips.
	FRichCurve MakeCurve()
	{
		FRichCurve Curve;
		for (const FVector2f& Key : { FVector2f(0.f, 0.2f), FVector2f(1.f, 0.2f), FVector2f(1.1f, 5.f), FVector2f(1.4f, 5.f), FVector2f(1.5f, 0.2f), FVector2f(2.2f, 0.2f), FVector2f(2.3f, 5.f),
			FVector2f(2.7f, 5.f), FVector2f(2.8f, 0.2f), FVector2f(4.f, 0.2f) })
		{
			Curve.AddKey(Key.X, Key.Y);
		}
		return Curve;
	}

	// The sum of scale times frame time over frames of these lengths, in turn. A jump goes on where it lands with what is left of its frame.
	float PlayFrames(const FBFBossTurnCurve& Turn, bool bJump, TConstArrayView<float> FrameSeconds)
	{
		float Sum = 0.f;
		float Position = Start;
		for (int32 Frame = 0; Position < Lock; ++Frame)
		{
			const float Step = FrameSeconds[Frame % FrameSeconds.Num()];
			Sum += Turn.GetScale(Position, Step) * Step;
			const bool bJumps = bJump && Position < Skipped.Min && Position + Step >= Skipped.Min;
			Position += Step + (bJumps ? Skipped.Size() : 0.f);
		}
		return Sum;
	}
}

bool FBFBossTurnCurveTest::RunTest(const FString& Parameters)
{
	using namespace BFBossTurnCurveTestData;

	const FBFBossTurnCurve Whole(MakeCurve(), Start, Lock, FFloatInterval());
	const FBFBossTurnCurve Jumping(MakeCurve(), Start, Lock, Skipped);
	const TArray<float> Rates[] = { { 1.f / 60.f }, { 1.f / 30.f }, { 0.1f }, { 1.f / 60.f, 0.35f, 1.f / 120.f } };
	for (const TArray<float>& Frames : Rates)
	{
		const FString Pace = FString::JoinBy(Frames, TEXT(", "), [](float Seconds) { return FString::Printf(TEXT("%.3f s"), Seconds); });
		TestEqual(FString::Printf(TEXT("The whole curve turns as far as the constant rate in frames of %s"), *Pace), PlayFrames(Whole, false, Frames), Lock - Start, 0.01f);
		TestEqual(FString::Printf(TEXT("So does the curve with a jump over a swing in frames of %s"), *Pace), PlayFrames(Jumping, true, Frames), Lock - Start - Skipped.Size(), 0.01f);
	}

	constexpr float Frame = 1.f / 60.f;
	TestTrue(TEXT("The turn gathers in the swing"), Whole.GetScale(1.25f, Frame) > 1.f && Whole.GetScale(0.7f, Frame) < 0.5f);
	TestEqual(TEXT("After the lock there is no turn"), Whole.GetScale(Lock, Frame), 0.f);

	TestFalse(TEXT("A curve without keys is not set"), FBFBossTurnCurve(FRichCurve(), Start, Lock, FFloatInterval()).IsSet());
	FRichCurve Nothing;
	Nothing.AddKey(0.f, 0.f);
	TestFalse(TEXT("A curve with nothing under it is not set"), FBFBossTurnCurve(Nothing, Start, Lock, FFloatInterval()).IsSet());
	return true;
}

#endif
