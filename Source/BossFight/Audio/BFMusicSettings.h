#pragma once

#include "Engine/DataAsset.h"
#include "BFMusicSettings.generated.h"

class USoundBase;
class USoundWave;

// One piece of music and how it comes and goes (specs Q-082 and Q-084).
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFMusicSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// The MetaSound that plays the track. Its inputs are in BFMusicComponent.cpp.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Track")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Track")
	TObjectPtr<USoundWave> Wave;

	// The track plays from its start once, and from here on it repeats.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Track", meta = (ClampMin = 0.0, Units = "s"))
	float LoopStartSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Track", meta = (ClampMin = 0.0, Units = "s"))
	float LoopSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Volume", meta = (ClampMin = 0.0, ClampMax = 4.0, Units = "Multiplier"))
	float Volume = 1.f;

	// The share of the volume that is left while the game is paused.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Volume", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float PausedShare = 1.f;

	// From silence, as the track starts.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = 0.0, Units = "s"))
	float FadeInSeconds = 0.f;

	// Into the pause and out of it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = 0.0, Units = "s"))
	float PauseFadeSeconds = 0.f;

	// Shorter than the victory banner's delay: its sound comes after the music.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = 0.0, Units = "s"))
	float VictoryFadeSeconds = 0.f;

	// Shorter than the death banner's delay.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = 0.0, Units = "s"))
	float DeathFadeSeconds = 0.f;

	// At a restart and on the way to another map. It goes on while the map loads, and has to end before the next screen shows. The clamp is
	// for the shortest way from the title into the fight. BossFight.Music.EndsInTime holds each track to its own limit.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = 0.0, ClampMax = 0.25, Units = "s"))
	float LeaveFadeSeconds = 0.f;
};
