#pragma once

#include "CoreMinimal.h"
#include "BFHitGrade.generated.h"

UENUM(BlueprintType)
enum class EBFHitGrade : uint8
{
	Stagger,
	SmallBlow,
	LargeBlow,
	Faceplant
};
