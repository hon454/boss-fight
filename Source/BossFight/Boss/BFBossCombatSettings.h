#pragma once

#include "Engine/DataAsset.h"
#include "BFBossCombatSettings.generated.h"

class UBFBossIntroSettings;
class UBFBossVoiceSettings;

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossCombatSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	// The name the boss health bar shows.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Encounter")
	FText DisplayName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Encounter", meta = (ClampMin = 0.0, Units = "cm"))
	float AwakenDistance = 3500.f;

	// The intro the first meeting plays. Without it the boss wakes on its own.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Encounter")
	TObjectPtr<const UBFBossIntroSettings> Intro;

	// The voice between attacks. Empty keeps the boss quiet there.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Encounter")
	TObjectPtr<const UBFBossVoiceSettings> Voice;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Approach", meta = (ClampMin = 0.0, Units = "cm"))
	float ApproachStopDistance = 985.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Approach", meta = (ClampMin = 0.0, Units = "cm"))
	float ApproachStartDistance = 1050.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recover", meta = (ClampMin = 0.0, Units = "s"))
	float ReselectSeconds = 0.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recover", meta = (ClampMin = 0.0, Units = "s"))
	float RecoverSeconds = 1.5f;

	// The Recovery time is rolled between RecoverSeconds minus this and RecoverSeconds plus this.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Recover", meta = (ClampMin = 0.0, Units = "s"))
	float RecoverDeviationSeconds = 0.5f;
};
