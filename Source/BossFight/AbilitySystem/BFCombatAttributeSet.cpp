#include "AbilitySystem/BFCombatAttributeSet.h"

#include "BossFight.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Combat/BFDamageRules.h"
#include "GameplayEffect.h"
#include "GameplayEffectExtension.h"

void UBFCombatAttributeSet::FillVitalsToMax()
{
	if (UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent())
	{
		ASC->SetNumericAttributeBase(GetHPAttribute(), GetMaxHP());
	}
}

void UBFCombatAttributeSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UBFCombatAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UBFCombatAttributeSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);
	if (Attribute == GetMaxHPAttribute())
	{
		ClampCurrentToMax(GetHPAttribute(), GetHP(), NewValue);
	}
}

bool UBFCombatAttributeSet::PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data)
{
	HPBeforeEffect = GetHP();
#if !UE_BUILD_SHIPPING
	LimitHPLoss(Data.EvaluatedData);
#endif
	return Super::PreGameplayEffectExecute(Data);
}

void UBFCombatAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);
	if (Data.EvaluatedData.Attribute != GetHPAttribute())
	{
		return;
	}

	const float OldHP = HPBeforeEffect;
	const float NewHP = GetHP();
	const FGameplayEffectContextHandle& Context = Data.EffectSpec.GetContext();
	const bool bGuarded = Data.EffectSpec.GetDynamicAssetTags().HasTagExact(BFGameplayTags::Damage_Guarded);
	if (bGuarded)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFHP guarded owner=%s old=%.2f new=%.2f causer=%s frame=%llu"), *GetNameSafe(GetOwningActor()), OldHP, NewHP, *GetNameSafe(Context.GetEffectCauser()), GFrameCounter);
	}
#if !UE_BUILD_SHIPPING
	if (LossKeptOff > 0.f)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFHP protected owner=%s old=%.2f new=%.2f kept_off=%.2f guarded=%d frame=%llu"), *GetNameSafe(GetOwningActor()), OldHP, NewHP, LossKeptOff, bGuarded ? 1 : 0, GFrameCounter);
		if (!bGuarded)
		{
			OnDamaged.Broadcast(Context, OldHP - NewHP + LossKeptOff);
		}
		return;
	}
#endif
	switch (bGuarded ? BFDamageRules::ClassifyGuardedHPChange(OldHP, NewHP) : BFDamageRules::ClassifyHPChange(OldHP, NewHP))
	{
	case EBFHPChange::Damaged:
		UE_LOG(LogBossFight, Log, TEXT("BFHP damaged owner=%s old=%.2f new=%.2f causer=%s frame=%llu"), *GetNameSafe(GetOwningActor()), OldHP, NewHP, *GetNameSafe(Context.GetEffectCauser()), GFrameCounter);
		OnDamaged.Broadcast(Context, OldHP - NewHP);
		break;
	case EBFHPChange::OutOfHP:
		UE_LOG(LogBossFight, Log, TEXT("BFHP out of hp owner=%s old=%.2f new=%.2f causer=%s frame=%llu"), *GetNameSafe(GetOwningActor()), OldHP, NewHP, *GetNameSafe(Context.GetEffectCauser()), GFrameCounter);
		OnOutOfHP.Broadcast(Context, OldHP - NewHP);
		break;
	case EBFHPChange::None:
		break;
	}
}

#if !UE_BUILD_SHIPPING
// Before the effect changes the HP: put back afterwards, the HP bar would drop and rise, and a killing blow would have killed.
void UBFCombatAttributeSet::LimitHPLoss(FGameplayModifierEvaluatedData& EvaluatedData)
{
	LossKeptOff = 0.f;
	if (HPProtection == EBFHPProtection::None || EvaluatedData.Attribute != GetHPAttribute() || EvaluatedData.ModifierOp != EGameplayModOp::AddBase || HPBeforeEffect <= 0.f)
	{
		return;
	}
	const float Loss = FMath::Max(-EvaluatedData.Magnitude, 0.f);
	const float Allowed = HPProtection == EBFHPProtection::KeepHP ? 0.f : FMath::Max(HPBeforeEffect - 1.f, 0.f);
	LossKeptOff = FMath::Max(Loss - Allowed, 0.f);
	EvaluatedData.Magnitude += LossKeptOff;
	ProtectedHPLossCount += LossKeptOff > 0.f ? 1 : 0;
}
#endif

void UBFCombatAttributeSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	if (Attribute == GetHPAttribute())
	{
		NewValue = ClampToRange(NewValue, GetMaxHP());
	}
	else if (Attribute == GetMaxHPAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.f);
	}
}
