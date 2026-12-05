#pragma once

#include "EnhancedInputComponent.h"
#include "Input/BFInputConfig.h"

namespace BFInputBinding
{
	template <class UserClass>
	void BindAbilityInputTags(UEnhancedInputComponent& InputComponent, const UBFInputConfig& Config, UserClass* Object,
		void (UserClass::*PressedFunc)(FGameplayTag), void (UserClass::*ReleasedFunc)(FGameplayTag))
	{
		for (const FBFInputTagMapping& Mapping : Config.AbilityInputMappings)
		{
			if (Mapping.InputAction && Mapping.InputTag.IsValid())
			{
				InputComponent.BindAction(Mapping.InputAction, ETriggerEvent::Started, Object, PressedFunc, Mapping.InputTag);
				InputComponent.BindAction(Mapping.InputAction, ETriggerEvent::Completed, Object, ReleasedFunc, Mapping.InputTag);
			}
		}
	}
}
