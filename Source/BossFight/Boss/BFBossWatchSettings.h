#pragma once

#include "Boss/BFBossLookAtRules.h"
#include "Boss/BFBossLookAtSettings.h"
#include "BFBossWatchSettings.generated.h"

// How the head follows the target while the boss stands, walks and turns between attacks. It lets go in AlphaBlendOutSeconds when an attack
// starts.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossWatchSettings : public UBFBossLookAtSettings
{
	GENERATED_BODY()

public:
	// How much of the clip's head motion the look-at replaces. Below 1 the breathing and the sway of the walk stay.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Watch", meta = (ClampMin = 0.0, ClampMax = 1.0))
	float Weight = 0.f;

	// The fastest the look-at turns the head away from the clip and back, whatever the follow speed and the blends ask for.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Watch", meta = (ClampMin = 1.0, Units = "deg/s"))
	float MaxTurnDegreesPerSecond = 1.f;

	// How far the neck goes up at its root while the boss watches. Between attacks the neck bones turn only sideways and keep the clip's curve, so
	// this is what keeps the jaw off the floor when the head looks down at the target.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Watch", meta = (ClampMin = 0.0, ClampMax = 45.0, Units = "deg"))
	float NeckLiftDegrees = 0.f;

	// A point that the head's turn and the clip do not move, this far ahead of the boss's origin at the middle of the neck. The side of the head and
	// the direction to a close target are measured from here.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Watch|Close", meta = (ClampMin = 0.0, Units = "cm"))
	float SteadyForwardDistance = 0.f;

	// How far the target is from the steady point when the head takes its direction only from there.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Watch|Close", meta = (ClampMin = 0.0, Units = "cm"))
	float CloseDistance = 0.f;

	// How far the target is from the steady point when the head aims at it from its own place.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Watch|Close", meta = (ClampMin = 0.0, Units = "cm"))
	float FarDistance = 0.f;

	// How far the target is from the pivot on the head, on the ground, when the head takes its direction only from the steady point. The turned head
	// can hang right over a target that is far from the steady point.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Watch|Close", meta = (ClampMin = 0.0, Units = "cm"))
	float HeadCloseDistance = 0.f;

	// How far the target is from the pivot on the head when this distance no longer changes the aim.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Watch|Close", meta = (ClampMin = 0.0, Units = "cm"))
	float HeadFarDistance = 0.f;

	// How far past the line straight behind the steady point the target goes before the head swings over to its side.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Watch", meta = (ClampMin = 0.0, ClampMax = 90.0, Units = "deg"))
	float SideSwitchDegrees = 0.f;

	FBFBossLookAtSteadyPoint GetSteadyPoint() const { return { SteadyForwardDistance, CloseDistance, FarDistance, HeadCloseDistance, HeadFarDistance, SideSwitchDegrees }; }
};
