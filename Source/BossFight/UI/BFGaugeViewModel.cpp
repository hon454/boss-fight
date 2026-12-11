#include "UI/BFGaugeViewModel.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "GameplayEffectTypes.h"
#include "GameplayEffectExtension.h"
#include "GameplayEffect.h"
#include "GameplayTagContainer.h"
#include "UI/BFHealthBarSettings.h"

void UBFGaugeViewModel::Bind(UAbilitySystemComponent* InAbilitySystem, const FGameplayAttribute& InCurrentAttribute, const FGameplayAttribute& InMaxAttribute, const UBFHealthBarSettings* InSettings)
{
	Unbind();
	AbilitySystem = InAbilitySystem;
	CurrentAttribute = InCurrentAttribute;
	MaxAttribute = InMaxAttribute;
	Settings = InSettings;
	if (InAbilitySystem)
	{
		CurrentChangedHandle = InAbilitySystem->GetGameplayAttributeValueChangeDelegate(CurrentAttribute).AddUObject(this, &ThisClass::OnCurrentChanged);
		MaxChangedHandle = InAbilitySystem->GetGameplayAttributeValueChangeDelegate(MaxAttribute).AddUObject(this, &ThisClass::OnMaxChanged);
	}
	Refresh(false);
	SetDelayedFill(FBFDelayedFill{FillPercent, 0.f});
}

void UBFGaugeViewModel::Unbind()
{
	if (UAbilitySystemComponent* ASC = AbilitySystem.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(CurrentAttribute).Remove(CurrentChangedHandle);
		ASC->GetGameplayAttributeValueChangeDelegate(MaxAttribute).Remove(MaxChangedHandle);
	}
	AbilitySystem.Reset();
	CurrentChangedHandle.Reset();
	MaxChangedHandle.Reset();
}

void UBFGaugeViewModel::Tick(float DeltaSeconds)
{
	SetDisplayedFill(BFHealthBarRules::AdvanceDisplayedFill(FillPercent, TargetFill, DeltaSeconds, Settings ? Settings->FillRiseSmoothingSeconds : 0.f));
	const float DrainPerSecond = Settings ? Settings->DelayedDrainPerSecond : 0.f;
	SetDelayedFill(BFHealthBarRules::Advance(Delayed, FillPercent, DeltaSeconds, DrainPerSecond));
}

void UBFGaugeViewModel::OnCurrentChanged(const FOnAttributeChangeData& Data)
{
	FGameplayTagContainer AssetTags;
	if (Data.GEModData)
	{
		Data.GEModData->EffectSpec.GetAllAssetTags(AssetTags);
	}
	Refresh(AssetTags.HasTagExact(BFGameplayTags::Effect_ContinuousDrain));
}

void UBFGaugeViewModel::OnMaxChanged(const FOnAttributeChangeData& Data)
{
	Refresh(false);
}

void UBFGaugeViewModel::Refresh(bool bContinuousDrain)
{
	const UAbilitySystemComponent* ASC = AbilitySystem.Get();
	const float Current = ASC ? ASC->GetNumericAttribute(CurrentAttribute) : 0.f;
	const float Max = ASC ? ASC->GetNumericAttribute(MaxAttribute) : 0.f;
	const float OldFill = FillPercent;
	TargetFill = BFHealthBarRules::GetFillPercent(Current, Max);
	const float NewFill = BFHealthBarRules::AdvanceDisplayedFill(OldFill, TargetFill, 0.f, Settings ? Settings->FillRiseSmoothingSeconds : 0.f);

	UE_MVVM_SET_PROPERTY_VALUE(FillPercent, NewFill);
	if (Settings)
	{
		UE_MVVM_SET_PROPERTY_VALUE(BarLength, BFHealthBarRules::GetBarLength(Max, Settings->LengthPerPoint, Settings->MaxBarLength));
		UE_MVVM_SET_PROPERTY_VALUE(BarHeight, Settings->BarHeight);
	}
	SetDelayedFill(BFHealthBarRules::OnFillChanged(Delayed, OldFill, NewFill, Settings ? Settings->DelayedHoldSeconds : 0.f, bContinuousDrain));
}

void UBFGaugeViewModel::SetDisplayedFill(float NewFill)
{
	const float OldFill = FillPercent;
	UE_MVVM_SET_PROPERTY_VALUE(FillPercent, NewFill);
	SetDelayedFill(BFHealthBarRules::OnFillChanged(Delayed, OldFill, NewFill, 0.f));
}

void UBFGaugeViewModel::SetDelayedFill(const FBFDelayedFill& NewDelayed)
{
	Delayed = NewDelayed;
	UE_MVVM_SET_PROPERTY_VALUE(DelayedFillPercent, Delayed.Percent);
}
