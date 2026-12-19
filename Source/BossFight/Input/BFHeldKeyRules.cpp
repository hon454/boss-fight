#include "Input/BFHeldKeyRules.h"

#include "EnhancedActionKeyMapping.h"
#include "InputAction.h"

TArray<FKey> BFHeldKeyRules::FindButtonKeys(TConstArrayView<FEnhancedActionKeyMapping> Mappings)
{
	TArray<FKey> Keys;
	for (const FEnhancedActionKeyMapping& Mapping : Mappings)
	{
		if (Mapping.Action && Mapping.Action->ValueType == EInputActionValueType::Boolean && Mapping.Key.IsDigital())
		{
			Keys.AddUnique(Mapping.Key);
		}
	}
	return Keys;
}
