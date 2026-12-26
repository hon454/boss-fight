#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BFBossVoiceSettings.generated.h"

// What a voice is for, from the weakest to the strongest. One voice sounds at a time, and a stronger one stops a weaker one.
UENUM(BlueprintType)
enum class EBFBossVoice : uint8
{
	Idle,
	Windup,
	Strike,
	Shout,
	Roar,
	Death
};

USTRUCT(BlueprintType)
struct FBFBossIdleVoice
{
	GENERATED_BODY()

	// Holds the sound. It is on for Seconds.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Voice", meta = (Categories = "GameplayCue"))
	FGameplayTag Cue;

	// How long the sound is.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Voice", meta = (ClampMin = 0.1, Units = "s"))
	float Seconds = 1.f;

	// How often it is chosen, against the others.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Voice", meta = (ClampMin = 0.0))
	float Weight = 1.f;
};

// The voice of a boss between attacks. The voices of the attacks are cues on their montages.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossVoiceSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// The one that was heard last is not chosen again, so there are at least two.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Idle")
	TArray<FBFBossIdleVoice> IdleVoices;

	// From the end of one idle voice to the start of the next. The attacks in between count.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Idle", meta = (ClampMin = 0.0, Units = "s"))
	FFloatInterval IdleGapSeconds = FFloatInterval(4.f, 8.f);

	// How long the boss has stood or walked freely before an idle voice may start.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Idle", meta = (ClampMin = 0.0, Units = "s"))
	float SettleSeconds = 0.4f;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif
};
