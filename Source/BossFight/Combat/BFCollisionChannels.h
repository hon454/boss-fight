#pragma once

#include "Engine/EngineTypes.h"

namespace BFCollisionChannels
{
	inline constexpr ECollisionChannel HitDetection = ECC_GameTraceChannel1;
	inline constexpr ECollisionChannel BossBounds = ECC_GameTraceChannel2;
	inline constexpr ECollisionChannel PlayerBounds = ECC_GameTraceChannel3;
}
