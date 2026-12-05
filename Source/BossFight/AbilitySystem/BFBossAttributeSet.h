#pragma once

#include "AbilitySystem/BFAttributeSet.h"
#include "BFBossAttributeSet.generated.h"

UCLASS()
class BOSSFIGHT_API UBFBossAttributeSet : public UBFAttributeSet
{
	GENERATED_BODY()

public:
	BF_ATTRIBUTE_ACCESSORS(UBFBossAttributeSet, Stance);
	BF_ATTRIBUTE_ACCESSORS(UBFBossAttributeSet, MaxStance);

	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

	UPROPERTY(BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Stance;

	UPROPERTY(BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MaxStance;
};
