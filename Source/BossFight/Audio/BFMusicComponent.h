#pragma once

#include "Audio/BFMusicRules.h"
#include "Components/ActorComponent.h"
#include "BFMusicComponent.generated.h"

class UAudioComponent;
class UBFMusicSettings;

// Plays one track. The fight's game mode has one that plays while the fight is on (spec Q-082), and the title's HUD one that plays from the
// title's first frame (spec Q-084).
UCLASS()
class BOSSFIGHT_API UBFMusicComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFMusicComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	EBFMusicCue GetCue() const { return Cue; }
	UAudioComponent* GetMusic() const { return Music; }

	// Another map was chosen: the music ends, and stays so until that map opens. A fight says so through UBFFightFlowSubsystem.
	void Leave();

	// Set by the owner's constructor. The music waits for no fight.
	bool bOnTitle = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Music")
	TObjectPtr<const UBFMusicSettings> Settings;

private:
	FBFMusicQuery MakeQuery() const;
	void Refresh();
	void SetCue(EBFMusicCue NewCue);
	void Start(float Volume);
	void ChangeVolume(float Volume, float Seconds);
	void End();

	// It belongs to no world, so the start of a map load does not cut the end of its fade.
	UPROPERTY()
	TObjectPtr<UAudioComponent> Music;

	EBFMusicCue Cue = EBFMusicCue::None;
	float SentVolume = 0.f;
	bool bLeaving = false;
};
