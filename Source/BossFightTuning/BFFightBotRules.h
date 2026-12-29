#pragma once

#include "CoreMinimal.h"
#include "Player/BFIntroRules.h"

struct FRandomStream;

enum class EBFFightBotSpacing : uint8
{
	Melee,
	// At one of the places in turn from which the boss does the attacks that the melee never shows.
	Away
};

enum class EBFFightBotStall : uint8
{
	None,
	BossHPStands,
	FightTooLong
};

// What the bot knows in one frame. The distances are horizontal, in cm. Directions have X on the way to the boss and Y to the right of it.
struct FBFFightBotView
{
	double Seconds = 0.0;
	double SecondsSinceHit = 0.0;
	FVector2D ToBoss = FVector2D::ZeroVector;
	FVector2D BossForward = FVector2D(-1.0, 0.0);
	// The nearest part of the boss's body that a sword reaches from the ground. Its yaw is off X, plus to the right.
	float PartDistance = 0.f;
	float PartYaw = 0.f;
	float StaminaShare = 1.f;
	bool bLockedOn = false;
	bool bBossAttacks = false;
	bool bMortal = false;
	bool bHoldsAttacks = false;
};

// What the bot means to do next. It starts anew with each fight.
struct FBFFightBotPlan
{
	EBFFightBotSpacing Spacing = EBFFightBotSpacing::Away;
	double SpacingUntil = 0.0;
	int32 NextPlace = 0;
	double NextAttack = 0.0;
	double NextDodge = 0.0;
	double NextGuard = 0.0;
	double NextFlask = 0.0;
	double GuardUntil = 0.0;
	double SidestepUntil = 0.0;
	float Side = 1.f;
	bool bLocksOn = true;
	bool bSprints = false;
};

struct FBFFightBotAction
{
	FVector2D Move = FVector2D::ZeroVector;
	bool bLockOn = false;
	bool bAttack = false;
	bool bDodge = false;
	bool bSprint = false;
	bool bGuard = false;
	bool bFlask = false;
};

namespace BFFightBotRules
{
	constexpr float HitchMs = 33.3f;
	constexpr double BossHPStandsSeconds = 90.0;
	constexpr double LongestFightSeconds = 15.0 * 60.0;
	constexpr double ActAfterClearSeconds = 0.75;

	// Like a player, the bot first sees the whole screen: it acts this long after the opening and the intro are clear. Ask in every frame.
	BOSSFIGHTTUNING_API bool CanAct(float OpeningDarkness, EBFIntroPhase IntroPhase, double Now, TOptional<double>& ClearSince);

	BOSSFIGHTTUNING_API FBFFightBotAction Decide(const FBFFightBotView& View, FBFFightBotPlan& Plan, FRandomStream& Random);

	// How far the look stick is tipped, -1 to 1. Like a thumb, it is tipped by how far off the bot looks and takes time to get there.
	BOSSFIGHTTUNING_API float StepLookStick(float Tilt, float YawOff, float DeltaSeconds);

	BOSSFIGHTTUNING_API EBFFightBotStall FindStall(double SecondsSinceBossHPFell, double FightSeconds);

	// The fights count from 0. One fight in the middle is for the death and the retry; if the bot wins it, the next one is.
	BOSSFIGHTTUNING_API bool IsMortalFight(int32 Fight, int32 NumFights, bool bHasLost);

	// The average of the slowest hundredth of the frames, at least one frame, as frames in a second. 0 without a frame.
	BOSSFIGHTTUNING_API float GetOnePercentLow(TArray<float> FrameMs);
}
