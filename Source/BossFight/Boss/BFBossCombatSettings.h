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

	// The boss that has stayed this long within RelocateRadius moves to another place with its next action.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relocate", meta = (ClampMin = 0.0, Units = "s"))
	float RelocateAfterSeconds = 18.f;

	// The boss stays where it woke up for at least this long. The time it slept there does not count.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relocate", meta = (ClampMin = 0.0, Units = "s"))
	float RelocateAfterAwakenSeconds = 20.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relocate", meta = (ClampMin = 0.0, Units = "cm"))
	float RelocateRadius = 500.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relocate", meta = (ClampMin = 0.0, Units = "cm"))
	float RelocateWalkDistance = 1000.f;

	// The walk goes at most this far to a side of straight ahead, or RelocateWalkWideAngle when no such way passes the target.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relocate", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float RelocateWalkMaxAngle = 60.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relocate", meta = (ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float RelocateWalkWideAngle = 90.f;

	// How far to a side of the target the way of the boss's head stays.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relocate", meta = (ClampMin = 0.0, Units = "cm"))
	float RelocateSideDistance = 700.f;

	// How far the tip of the boss's head is ahead of its root while it walks.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relocate", meta = (ClampMin = 0.0, Units = "cm"))
	float RelocateHeadReach = 1500.f;

	// The walk ends where it is after this long. The turn before the walk does not count.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Relocate", meta = (ClampMin = 0.0, Units = "s"))
	float RelocateWalkMaxSeconds = 6.f;
};
