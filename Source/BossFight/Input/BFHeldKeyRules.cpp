#include "Input/BFHeldKeyRules.h"

#include "EnhancedActionKeyMapping.h"
#include "InputAction.h"

TArray<FKey> BFHeldKeyRules::FindButtonKeys(TConstArrayView<FEnhancedActionKeyMapping> Mappings, const UInputAction* LiveAction)
{
	TArray<FKey> Keys;
	for (const FEnhancedActionKeyMapping& Mapping : Mappings)
	{
		if (Mapping.Action && Mapping.Action != LiveAction && Mapping.Action->ValueType == EInputActionValueType::Boolean && Mapping.Key.IsDigital())
		{
			Keys.AddUnique(Mapping.Key);
		}
	}
	return Keys;
}

TArray<FKey> BFHeldKeyRules::FindActionKeys(TConstArrayView<FEnhancedActionKeyMapping> Mappings, const UInputAction& Action)
{
	TArray<FKey> Keys;
	for (const FEnhancedActionKeyMapping& Mapping : Mappings)
	{
		if (Mapping.Action == &Action && Mapping.Key.IsDigital())
		{
			Keys.AddUnique(Mapping.Key);
		}
	}
	return Keys;
}

TArray<FKey> BFHeldKeyRules::FindMoveSources(TConstArrayView<FEnhancedActionKeyMapping> Mappings, const UInputAction& MoveAction, TFunctionRef<bool(const FKey&)> IsPressed)
{
	TArray<FKey> Pressed = FindActionKeys(Mappings, MoveAction).FilterByPredicate(IsPressed);
	if (!Pressed.IsEmpty())
	{
		return Pressed;
	}
	TArray<FKey> Sticks;
	for (const FEnhancedActionKeyMapping& Mapping : Mappings)
	{
		if (Mapping.Action == &MoveAction && !Mapping.Key.IsDigital())
		{
			Sticks.AddUnique(Mapping.Key);
		}
	}
	return Sticks;
}
