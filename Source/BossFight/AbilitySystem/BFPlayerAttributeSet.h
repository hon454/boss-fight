#pragma once

#include "AbilitySystem/BFAttributeSet.h"
#include "BFPlayerAttributeSet.generated.h"

UCLASS()
class BOSSFIGHT_API UBFPlayerAttributeSet : public UBFAttributeSet
{
	GENERATED_BODY()

public:
	BF_ATTRIBUTE_ACCESSORS(UBFPlayerAttributeSet, Stamina);
	BF_ATTRIBUTE_ACCESSORS(UBFPlayerAttributeSet, MaxStamina);

	virtual void FillVitalsToMax() override;

	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

	UPROPERTY(BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Stamina;

	UPROPERTY(BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MaxStamina;
};
