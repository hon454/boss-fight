#pragma once

#include "UI/BFHealthBarSettings.h"
#include "BFBossHealthBarSettings.generated.h"

// The boss health bar adds a fade to the gauge settings. Its length is fixed by the widget, so LengthPerPoint is not used.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossHealthBarSettings : public UBFHealthBarSettings
{
	GENERATED_BODY()

public:
	// Seconds the bar takes to appear and to disappear. 0 shows and hides it at once.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Presence", meta = (ClampMin = 0.0, Units = "s"))
	float FadeInSeconds = 0.f;
};
