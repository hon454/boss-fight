#pragma once

#include "CoreMinimal.h"
#include "BFShockwave.generated.h"

// A blow over the ground around the attacker, wider than the body that deals it. It belongs to the hit window that is open at StartTime,
// so that window's body and its shockwave together hit a target once.
USTRUCT(BlueprintType)
struct FBFShockwave
{
	GENERATED_BODY()

	// In montage seconds, inside a hit window. The middle stays where the attacker's root was at this moment.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shockwave", meta = (ClampMin = 0.0, Units = "s"))
	float StartTime = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shockwave", meta = (ClampMin = 0.0, Units = "s"))
	float Duration = 0.f;

	// 0 turns the shockwave off.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shockwave", meta = (ClampMin = 0.0, Units = "cm"))
	float Radius = 0.f;

	// A guard blocks the shockwave whichever way the target faces. The body of the same attack is guarded facing the attacker.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Shockwave")
	bool bGuardedFromAnySide = false;

	bool IsSet() const { return Radius > 0.f && Duration > 0.f; }
};
