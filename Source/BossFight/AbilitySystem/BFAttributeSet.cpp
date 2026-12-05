#include "AbilitySystem/BFAttributeSet.h"

float UBFAttributeSet::ClampToRange(float Value, float Max)
{
	return FMath::Clamp(Value, 0.f, FMath::Max(Max, 0.f));
}

void UBFAttributeSet::ClampCurrentToMax(const FGameplayAttribute& CurrentAttribute, float CurrentValue, float NewMax)
{
	if (CurrentValue > NewMax)
	{
		if (UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent())
		{
			ASC->SetNumericAttributeBase(CurrentAttribute, ClampToRange(CurrentValue, NewMax));
		}
	}
}
