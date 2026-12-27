#pragma once

#include "CoreMinimal.h"

struct FBFFightBotHitch
{
	uint64 Frame = 0;
	double Seconds = 0.0;
	float Ms = 0.f;
	// The attack that ran in that frame, and for how long. Empty between attacks.
	FString Attack;
	double AttackSeconds = 0.0;
};

// What the fight is counted from.
struct FBFFightBotLook
{
	// Empty between attacks.
	FString BossAttack;
	float BossHP = 0.f;
	float PlayerHP = 0.f;
	bool bReacting = false;
	bool bDodging = false;
};

struct FBFFightBotFight
{
	// What began since the look before. A fight that has its result counts no more.
	void Count(const FBFFightBotLook& Before, const FBFFightBotLook& Now);

	// The unscaled time of each frame, from the frame in which the player gets the fight to the last blow.
	void AddFrame(uint64 Frame, float Ms, const FString& Attack, double AttackSeconds);

	bool bMortal = false;
	// "win", "loss" or "stuck". Empty while the fight runs.
	FString Result;
	double Seconds = 0.0;
	TArray<float> FrameMs;
	TArray<FBFFightBotHitch> Hitches;
	TMap<FString, int32> Attacks;
	int32 HitsLanded = 0;
	int32 HitsTaken = 0;
	int32 Dodges = 0;
	float LowestPlayerHP = 0.f;
};

struct FBFFightBotRecord
{
	FString ToJson() const;

	// "unfinished" until the bot ends the game by itself.
	FString Result = TEXT("unfinished");
	FString Commit;
	FString Note;
	FString StartedAt;
	TMap<FString, FString> Settings;
	TArray<FBFFightBotFight> Fights;
	// The attacks that the boss has and never did.
	TArray<FString> UnusedAttacks;
	// Where the bot got stuck, with what it knew.
	TMap<FString, FString> Stall;
};
