#pragma once

#include "AbilitySystem/BFAttributeSet.h"
#include "BFCombatAttributeSet.generated.h"

UCLASS()
class BOSSFIGHT_API UBFCombatAttributeSet : public UBFAttributeSet
{
	GENERATED_BODY()

public:
	BF_ATTRIBUTE_ACCESSORS(UBFCombatAttributeSet, HP);
	BF_ATTRIBUTE_ACCESSORS(UBFCombatAttributeSet, MaxHP);
	BF_ATTRIBUTE_ACCESSORS(UBFCombatAttributeSet, AttackPower);
	BF_ATTRIBUTE_ACCESSORS(UBFCombatAttributeSet, Poise);
	BF_ATTRIBUTE_ACCESSORS(UBFCombatAttributeSet, DamageNegationPhysical);
	BF_ATTRIBUTE_ACCESSORS(UBFCombatAttributeSet, DamageNegationFire);

	virtual void FillVitalsToMax() override;

	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

	UPROPERTY(BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData HP;

	UPROPERTY(BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MaxHP;

	UPROPERTY(BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData AttackPower;

	UPROPERTY(BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Poise;

	UPROPERTY(BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData DamageNegationPhysical;

	UPROPERTY(BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData DamageNegationFire;
};
