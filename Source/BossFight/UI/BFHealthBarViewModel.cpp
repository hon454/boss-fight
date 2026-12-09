#include "UI/BFHealthBarViewModel.h"

#include "AbilitySystemComponent.h"
#include "UI/BFHealthBarSettings.h"

void UBFHealthBarViewModel::Bind(UAbilitySystemComponent* InAbilitySystem, const FGameplayAttribute& InCurrentAttribute, const FGameplayAttribute& InMaxAttribute, const UBFHealthBarSettings* InSettings)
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
	Refresh();
	SetDelayedFill(FBFDelayedFill{FillPercent, 0.f});
}

void UBFHealthBarViewModel::Unbind()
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

void UBFHealthBarViewModel::Tick(float DeltaSeconds)
{
	const float DrainPerSecond = Settings ? Settings->DelayedDrainPerSecond : 0.f;
	SetDelayedFill(BFHealthBarRules::Advance(Delayed, FillPercent, DeltaSeconds, DrainPerSecond));
}

void UBFHealthBarViewModel::OnCurrentChanged(const FOnAttributeChangeData& Data)
{
	Refresh();
}

void UBFHealthBarViewModel::OnMaxChanged(const FOnAttributeChangeData& Data)
{
	Refresh();
}

void UBFHealthBarViewModel::Refresh()
{
	const UAbilitySystemComponent* ASC = AbilitySystem.Get();
	const float Current = ASC ? ASC->GetNumericAttribute(CurrentAttribute) : 0.f;
	const float Max = ASC ? ASC->GetNumericAttribute(MaxAttribute) : 0.f;
	const float OldFill = FillPercent;
	const float NewFill = BFHealthBarRules::GetFillPercent(Current, Max);

	UE_MVVM_SET_PROPERTY_VALUE(FillPercent, NewFill);
	if (Settings)
	{
		UE_MVVM_SET_PROPERTY_VALUE(BarLength, BFHealthBarRules::GetBarLength(Max, Settings->LengthPerPoint, Settings->MaxBarLength));
		UE_MVVM_SET_PROPERTY_VALUE(BarHeight, Settings->BarHeight);
	}
	SetDelayedFill(BFHealthBarRules::OnFillChanged(Delayed, OldFill, NewFill, Settings ? Settings->DelayedHoldSeconds : 0.f));
}

void UBFHealthBarViewModel::SetDelayedFill(const FBFDelayedFill& NewDelayed)
{
	Delayed = NewDelayed;
	UE_MVVM_SET_PROPERTY_VALUE(DelayedFillPercent, Delayed.Percent);
}
