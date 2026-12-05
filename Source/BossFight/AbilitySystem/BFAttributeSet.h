#pragma once

#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "BFAttributeSet.generated.h"

#define BF_ATTRIBUTE_ACCESSORS(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)

UCLASS(Abstract)
class BOSSFIGHT_API UBFAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	virtual void FillVitalsToMax() {}

protected:
	static float ClampToRange(float Value, float Max);
	void ClampCurrentToMax(const FGameplayAttribute& CurrentAttribute, float CurrentValue, float NewMax);
};
