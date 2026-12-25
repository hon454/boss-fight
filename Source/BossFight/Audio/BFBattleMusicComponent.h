#pragma once

#include "Audio/BFBattleMusicRules.h"
#include "Components/ActorComponent.h"
#include "BFBattleMusicComponent.generated.h"

class UAudioComponent;
class UBFBattleMusicSettings;

// Plays the battle music from the moment the fight begins until it ends (spec Q-082). The game mode owns it.
UCLASS()
class BOSSFIGHT_API UBFBattleMusicComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFBattleMusicComponent();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	EBFBattleMusicCue GetCue() const { return Cue; }
	const UAudioComponent* GetMusic() const { return Music; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Music")
	TObjectPtr<const UBFBattleMusicSettings> Settings;

private:
	FBFBattleMusicQuery MakeQuery() const;
	void Refresh();
	void SetCue(EBFBattleMusicCue NewCue);
	void Start(float Volume);
	void ChangeVolume(float Volume, float Seconds);
	void End();

	// It belongs to no world, so the start of a map load does not cut the end of its fade. The garbage collection later in the load ends it.
	UPROPERTY()
	TObjectPtr<UAudioComponent> Music;

	EBFBattleMusicCue Cue = EBFBattleMusicCue::None;
	float SentVolume = 0.f;
};
