#pragma once

#include "CoreMinimal.h"
#include "BFFootstepTypes.generated.h"

UENUM(BlueprintType)
enum class EBFFootstepStrength : uint8
{
	Light,
	Medium,
	Heavy
};

UENUM(BlueprintType)
enum class EBFFoot : uint8
{
	Left,
	Right
};
