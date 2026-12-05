#pragma once

#include "CoreMinimal.h"

namespace BFStaminaRules
{
	inline bool CanSpend(float Current)
	{
		return Current > 0.f;
	}
}
