#pragma once

#include "CoreMinimal.h"
#include "BFLocomotionGait.generated.h"

UENUM(BlueprintType)
enum class EBFLocomotionGait : uint8
{
	Walk,
	Run,
	Sprint
};
