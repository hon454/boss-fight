#pragma once

#include "Boss/BFBossVoiceRules.h"
#include "Components/ActorComponent.h"
#include "BFBossVoiceComponent.generated.h"

class ABFGameplayCueNotify_BossVoice;

// The voice of a boss. It lets one voice cue sound at a time, and turns the cues between attacks on and off. BFBossVoiceRules decides both. The
// combat component's settings hold the voice settings.
UCLASS(ClassGroup = Boss)
class BOSSFIGHT_API UBFBossVoiceComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFBossVoiceComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	// A voice cue asks for the turn as it comes on. True stops the voice that sounds, false says that a stronger one goes on.
	bool TakeTurn(ABFGameplayCueNotify_BossVoice& Cue);
	void EndTurn(const ABFGameplayCueNotify_BossVoice& Cue);
	// The voice that has the turn. Unset while the boss is quiet.
	TOptional<EBFBossVoice> GetVoice() const;

	// The cue of the idle voice that sounds, or an empty tag.
	FGameplayTag GetIdleCue() const { return IdleCue; }

private:
	const UBFBossVoiceSettings* GetSettings() const;
	bool HasFightBegun() const;
	void SetIdleCue(const FGameplayTag& Cue);

	FBFBossIdleVoiceState State;
	FRandomStream Random;
	FGameplayTag IdleCue;
	TWeakObjectPtr<ABFGameplayCueNotify_BossVoice> Turn;
};
