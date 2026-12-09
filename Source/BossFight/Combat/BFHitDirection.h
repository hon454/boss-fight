#pragma once

#include "CoreMinimal.h"
#include "BFHitDirection.generated.h"

UENUM(BlueprintType)
enum class EBFHitDirection : uint8
{
	Front,
	Back,
	Left,
	Right
};
