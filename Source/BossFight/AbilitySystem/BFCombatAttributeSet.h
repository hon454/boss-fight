#pragma once

#include "AbilitySystem/BFAttributeSet.h"
#include "BFCombatAttributeSet.generated.h"

struct FGameplayEffectContextHandle;

DECLARE_MULTICAST_DELEGATE_TwoParams(FBFHPLoweredDelegate, const FGameplayEffectContextHandle& /*Context*/, float /*Damage*/);

enum class EBFHPProtection : uint8
{
	None,
	KeepAboveZero,
	KeepHP
};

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
	BF_ATTRIBUTE_ACCESSORS(UBFCombatAttributeSet, GuardedDamageNegationPhysical);
	BF_ATTRIBUTE_ACCESSORS(UBFCombatAttributeSet, GuardedDamageNegationFire);

	virtual void FillVitalsToMax() override;

	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
	virtual bool PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;

#if !UE_BUILD_SHIPPING
	// For the cheats. The hits still land, with their reactions and sounds.
	void SetHPProtection(EBFHPProtection Protection) { HPProtection = Protection; }
	uint32 GetProtectedHPLossCount() const { return ProtectedHPLossCount; }
#endif

	FBFHPLoweredDelegate OnDamaged;
	FBFHPLoweredDelegate OnOutOfHP;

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

	UPROPERTY(BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData GuardedDamageNegationPhysical;

	UPROPERTY(BlueprintReadOnly, Category = "Combat", meta = (AllowPrivateAccess = true))
	FGameplayAttributeData GuardedDamageNegationFire;

	float HPBeforeEffect = 0.f;

#if !UE_BUILD_SHIPPING
	void LimitHPLoss(FGameplayModifierEvaluatedData& EvaluatedData);

	EBFHPProtection HPProtection = EBFHPProtection::None;
	float LossKeptOff = 0.f;
	uint32 ProtectedHPLossCount = 0;
#endif
};
