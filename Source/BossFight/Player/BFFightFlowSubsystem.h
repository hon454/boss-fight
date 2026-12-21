#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "BFFightFlowSubsystem.generated.h"

class ABFBossCharacter;

DECLARE_MULTICAST_DELEGATE_OneParam(FBFOnRetryStarted, int32 /* RetryCount */);
DECLARE_MULTICAST_DELEGATE_OneParam(FBFOnBossDefeated, ABFBossCharacter& /* Boss */);

// The fight flow manager (ADR 0030): takes the boss's defeat, and starts the retry a menu asks for, which respawns the player and
// resets every boss in place in one call. Counts the retries of this level.
UCLASS()
class BOSSFIGHT_API UBFFightFlowSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// Stands up the first player pawn, dead or alive, if it is an ABFPlayerCharacter. Nothing starts it on its own (spec Q-025 AC1).
	void StartRetry();
	int32 GetRetryCount() const { return RetryCount; }

	// A boss ran out of HP. The first defeat after a start or a retry is the victory; later calls change nothing.
	void HandleBossDefeated(ABFBossCharacter& Boss);
	bool IsBossDefeated() const { return bBossDefeated; }

	FBFOnBossDefeated OnBossDefeated;

	// Broadcast at the end of StartRetry, in the same call as the respawn and the boss reset.
	FBFOnRetryStarted OnRetryStarted;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	int32 RetryCount = 0;
	bool bBossDefeated = false;
};
