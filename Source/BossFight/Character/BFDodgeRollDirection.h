#pragma once

#include "CoreMinimal.h"
#include "BFDodgeRollDirection.generated.h"

UENUM(BlueprintType)
enum class EBFDodgeRollDirection : uint8
{
	Forward,
	Right,
	Left,
	BackRight,
	BackLeft
};
