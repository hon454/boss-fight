#include "Input/BFInputConfig.h"

const UInputAction* UBFInputConfig::FindNativeInputAction(const FGameplayTag& InputTag) const
{
	for (const FBFInputTagMapping& Mapping : NativeInputMappings)
	{
		if (Mapping.InputAction && Mapping.InputTag.MatchesTagExact(InputTag))
		{
			return Mapping.InputAction;
		}
	}
	return nullptr;
}
