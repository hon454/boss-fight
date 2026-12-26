#pragma once

#include "CoreMinimal.h"

struct FBFIntroEyeLook;

// The boss intro runs through these in order and never goes back. A retry goes straight to Done.
enum class EBFIntroPhase : uint8
{
	// The boss sleeps until the player comes near or hits it.
	Waiting,
	// The game darkens. The boss still sleeps.
	FadingOut,
	// The take plays and lights up.
	Playing,
	// The take darkens, at its end or when it is skipped.
	Ending,
	// Behind the black screen the boss goes to the end of its awakening and the game camera comes back.
	Black,
	// The fight has begun and lights up. The boss finishes its awakening.
	FadingIn,
	// No intro: it is over, or there is none.
	Done
};

enum class EBFIntroStart : uint8
{
	None,
	// The player came near: the take plays from its first cut, on the sleeping boss.
	FromSleep,
	// The player hit the boss: the take plays from the cut to its eye.
	FromWake,
	// The boss wakes as in a retry, without an intro.
	WakeOnly,
	// The boss is dead: the intro never plays.
	Cancel
};

struct FBFIntroStartQuery
{
	bool bBossDead = false;
	// False while the boss's tree does not run: nothing could wake the boss then.
	bool bBossDormant = false;
	bool bPlayerDead = false;
	bool bBossDamaged = false;
	float Distance = 0.f;
	float AwakenDistance = 0.f;
};

namespace BFIntroRules
{
	BOSSFIGHT_API EBFIntroStart DecideStart(const FBFIntroStartQuery& Query);

	// From the first darkening to the last lighting up.
	BOSSFIGHT_API bool IsRunning(EBFIntroPhase Phase);
	// The player has no control and sees neither the fight HUD nor the game camera.
	BOSSFIGHT_API bool HoldsTheFight(EBFIntroPhase Phase);
	BOSSFIGHT_API bool CanSkip(EBFIntroPhase Phase);
	// The screen is black or on its way there.
	BOSSFIGHT_API bool IsDark(EBFIntroPhase Phase);

	// The next darkness of the screen, 0 to 1, from the last one: a skip in the middle of a fade goes on from there.
	BOSSFIGHT_API float AdvanceDarkness(float Darkness, EBFIntroPhase Phase, float DeltaSeconds, float FadeSeconds);

	// The take darkens so that it is black when it ends.
	BOSSFIGHT_API bool ShouldEnd(float TakeSeconds, float TakeLength, float FadeSeconds);
	BOSSFIGHT_API bool ShouldReveal(float BlackSeconds, float MinBlackSeconds, float MaxBlackSeconds, bool bBossReady);

	// How open the boss's eyes are, 0 to 1. Before the opening the time is negative.
	BOSSFIGHT_API float EyesOpenAlpha(float SecondsSinceOpening, float OpenSeconds);
	BOSSFIGHT_API FRotator EyeLook(TConstArrayView<FBFIntroEyeLook> Looks, float SecondsSinceOpening, float DartSeconds);
	// How much of the sleep's montage is left to play this long before the boss wakes. LeftAtOpening of it is left as the eyes open, and lasts from
	// there until the boss wakes. 0: the montage runs with the take.
	BOSSFIGHT_API float SleepSecondsLeft(float SecondsToWake, float OpeningToWake, float LeftAtOpening);
	// The speed of the sleep's montage from the opening of the eyes until the boss wakes.
	BOSSFIGHT_API float SleepPlayRate(float OpeningToWake, float LeftAtOpening);
	// The time of the awakening's montage that belongs to a time of the take. It plays at SlowRate for SlowSeconds, then at its own speed.
	BOSSFIGHT_API float AwakenSeconds(float SecondsSinceWake, float SlowSeconds, float SlowRate);
	// Where the awakening's montage has to be now to reach ResumeSeconds as the black screen ends.
	BOSSFIGHT_API float ResumeAwakenFrom(float ResumeSeconds, float BlackSeconds, float MinBlackSeconds);
}
