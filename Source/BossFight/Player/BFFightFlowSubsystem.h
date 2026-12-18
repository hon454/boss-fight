#pragma once

#include "Subsystems/WorldSubsystem.h"
#include "BFFightFlowSubsystem.generated.h"

class ABFPlayerCharacter;

DECLARE_MULTICAST_DELEGATE_OneParam(FBFOnRetryStarted, int32 /* RetryCount */);

// The fight flow manager (ADR 0030): takes the player's death and starts the retry, which respawns the player and resets every
// boss in place in one call. Counts the retries of this level.
UCLASS()
class BOSSFIGHT_API UBFFightFlowSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// The dead player's body has come to rest. The retry starts RetryDelaySeconds later.
	void HandlePlayerDeathRested(ABFPlayerCharacter& Player, float RetryDelaySeconds);
	// Starts the retry now. Without a dead player it stands up the first player pawn if that is an ABFPlayerCharacter.
	void StartRetry();
	bool IsRetryPending() const;
	int32 GetRetryCount() const { return RetryCount; }

	// Broadcast at the end of StartRetry, in the same call as the respawn and the boss reset.
	FBFOnRetryStarted OnRetryStarted;

	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	TWeakObjectPtr<ABFPlayerCharacter> DeadPlayer;
	FTimerHandle RetryTimer;
	int32 RetryCount = 0;
};
