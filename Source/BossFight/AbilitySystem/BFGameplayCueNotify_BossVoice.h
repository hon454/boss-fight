#pragma once

#include "AbilitySystem/BFGameplayCueNotify_Looping.h"
#include "Boss/BFBossVoiceSettings.h"
#include "BFGameplayCueNotify_BossVoice.generated.h"

// A voice of a boss. Its looping sound plays while the cue is on, unless the boss's UBFBossVoiceComponent gives the turn to another voice. The
// sound's fade-out time is how long it takes to fall silent.
UCLASS(Abstract)
class BOSSFIGHT_API ABFGameplayCueNotify_BossVoice : public ABFGameplayCueNotify_Looping
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, Category = "Voice")
	EBFBossVoice Voice = EBFBossVoice::Idle;

	// A cue that comes on when its animation is already this far past the start of the notify stays silent. 0: it sounds however late it is.
	UPROPERTY(EditDefaultsOnly, Category = "Voice", meta = (ClampMin = 0, Units = "s"))
	float LatestStartSeconds = 0.f;

	// The cue stays on without its sound.
	void FallSilent();

protected:
	virtual bool WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) override;
	virtual bool OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) override;
};
