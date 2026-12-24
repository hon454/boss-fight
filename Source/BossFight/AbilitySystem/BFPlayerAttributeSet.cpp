#include "AbilitySystem/BFPlayerAttributeSet.h"

#include "AbilitySystem/BFStaminaRules.h"

void UBFPlayerAttributeSet::FillVitalsToMax()
{
	if (UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent())
	{
		ASC->SetNumericAttributeBase(GetStaminaAttribute(), GetMaxStamina());
		ASC->SetNumericAttributeBase(GetFlaskChargesAttribute(), GetMaxFlaskCharges());
	}
}

void UBFPlayerAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UBFPlayerAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UBFPlayerAttributeSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);
	if (Attribute == GetMaxStaminaAttribute())
	{
		ClampCurrentToMax(GetStaminaAttribute(), GetStamina(), NewValue);
	}
	else if (Attribute == GetMaxFlaskChargesAttribute())
	{
		ClampCurrentToMax(GetFlaskChargesAttribute(), GetFlaskCharges(), NewValue);
	}
}

void UBFPlayerAttributeSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetStaminaAttribute())
	{
		NewValue = BFStaminaRules::ClampStamina(NewValue, GetStamina(), GetMaxStamina(), ActiveStaminaFloor);
	}
	else if (Attribute == GetMaxStaminaAttribute() || Attribute == GetMaxFlaskChargesAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
	else if (Attribute == GetFlaskChargesAttribute())
	{
		NewValue = ClampToRange(NewValue, GetMaxFlaskCharges());
#if !UE_BUILD_SHIPPING
		if (bFlaskChargesKept)
		{
			NewValue = FMath::Max(NewValue, FMath::Min(GetFlaskCharges(), GetMaxFlaskCharges()));
		}
#endif
	}
}
