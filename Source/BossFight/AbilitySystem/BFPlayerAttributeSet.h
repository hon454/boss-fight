#pragma once

#include "AbilitySystem/BFAttributeSet.h"
#include "BFPlayerAttributeSet.generated.h"

UCLASS()
class BOSSFIGHT_API UBFPlayerAttributeSet : public UBFAttributeSet
{
	GENERATED_BODY()

public:
	BF_ATTRIBUTE_ACCESSORS(UBFPlayerAttributeSet, Vigor);
	BF_ATTRIBUTE_ACCESSORS(UBFPlayerAttributeSet, Endurance);
	BF_ATTRIBUTE_ACCESSORS(UBFPlayerAttributeSet, Strength);
	BF_ATTRIBUTE_ACCESSORS(UBFPlayerAttributeSet, Dexterity);
	BF_ATTRIBUTE_ACCESSORS(UBFPlayerAttributeSet, Stamina);
	BF_ATTRIBUTE_ACCESSORS(UBFPlayerAttributeSet, MaxStamina);

	virtual void FillVitalsToMax() override;

	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

	UPROPERTY(BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Vigor;

	UPROPERTY(BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Endurance;

	UPROPERTY(BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Strength;

	UPROPERTY(BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Dexterity;

	UPROPERTY(BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Stamina;

	UPROPERTY(BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MaxStamina;
};
