#pragma once

#include "Engine/DataAsset.h"
#include "BFBattleMusicSettings.generated.h"

class USoundBase;
class USoundWave;

// The music of one fight and how it comes and goes (spec Q-082).
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBattleMusicSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// The MetaSound that plays the track. Its inputs are in BFBattleMusicComponent.cpp.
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

	// Into the pause and out of it.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = 0.0, Units = "s"))
	float PauseFadeSeconds = 0.f;

	// Shorter than the victory banner's delay: its sound comes after the music.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = 0.0, Units = "s"))
	float VictoryFadeSeconds = 0.f;

	// Shorter than the death banner's delay.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = 0.0, Units = "s"))
	float DeathFadeSeconds = 0.f;

	// At a restart and on the way to the title. No longer than the wait before the title's map opens (ABFMenuHUD::OpenMapDelaySeconds): the
	// load cuts what is left.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fades", meta = (ClampMin = 0.0, Units = "s"))
	float LeaveFadeSeconds = 0.f;
};
