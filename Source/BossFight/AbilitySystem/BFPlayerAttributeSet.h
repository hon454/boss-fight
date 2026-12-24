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
	BF_ATTRIBUTE_ACCESSORS(UBFPlayerAttributeSet, FlaskCharges);
	BF_ATTRIBUTE_ACCESSORS(UBFPlayerAttributeSet, MaxFlaskCharges);

	virtual void FillVitalsToMax() override;
	void SetActiveStaminaFloor(float Floor) { ActiveStaminaFloor = FMath::Min(Floor, 0.f); }

#if !UE_BUILD_SHIPPING
	// For the cheats: a drink heals and spends no charge.
	void SetFlaskChargesKept(bool bKept) { bFlaskChargesKept = bKept; }
#endif

	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;

private:
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

	float ActiveStaminaFloor = 0.f;
#if !UE_BUILD_SHIPPING
	bool bFlaskChargesKept = false;
#endif

	UPROPERTY(BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData Stamina;

	UPROPERTY(BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MaxStamina;

	UPROPERTY(BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData FlaskCharges;

	UPROPERTY(BlueprintReadOnly, Category = "Player", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData MaxFlaskCharges;
};
