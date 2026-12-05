#include "AbilitySystem/BFBossAttributeSet.h"

void UBFBossAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UBFBossAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UBFBossAttributeSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);
	if (Attribute == GetMaxStanceAttribute())
	{
		ClampCurrentToMax(GetStanceAttribute(), GetStance(), NewValue);
	}
}

void UBFBossAttributeSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetStanceAttribute())
	{
		NewValue = ClampToRange(NewValue, GetMaxStance());
	}
	else if (Attribute == GetMaxStanceAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
}
