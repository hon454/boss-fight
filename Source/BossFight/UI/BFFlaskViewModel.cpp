#include "UI/BFFlaskViewModel.h"

#include "AbilitySystem/BFFlaskRules.h"
#include "AbilitySystemComponent.h"
#include "UI/BFFlaskIconSettings.h"

void UBFFlaskViewModel::Bind(UAbilitySystemComponent* InAbilitySystem, const FGameplayAttribute& InChargesAttribute, const FGameplayAttribute& InMaxChargesAttribute,
	const UBFFlaskIconSettings* InIconSettings)
{
	Unbind();
	AbilitySystem = InAbilitySystem;
	ChargesAttribute = InChargesAttribute;
	MaxChargesAttribute = InMaxChargesAttribute;
	IconSettings = InIconSettings;
	if (InAbilitySystem)
	{
		ChargesChangedHandle = InAbilitySystem->GetGameplayAttributeValueChangeDelegate(ChargesAttribute).AddUObject(this, &ThisClass::OnChargesChanged);
		MaxChargesChangedHandle = InAbilitySystem->GetGameplayAttributeValueChangeDelegate(MaxChargesAttribute).AddUObject(this, &ThisClass::OnChargesChanged);
	}
	Refresh();
}

void UBFFlaskViewModel::Unbind()
{
	if (UAbilitySystemComponent* ASC = AbilitySystem.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(ChargesAttribute).Remove(ChargesChangedHandle);
		ASC->GetGameplayAttributeValueChangeDelegate(MaxChargesAttribute).Remove(MaxChargesChangedHandle);
	}
	AbilitySystem.Reset();
	ChargesChangedHandle.Reset();
	MaxChargesChangedHandle.Reset();
}

void UBFFlaskViewModel::OnChargesChanged(const FOnAttributeChangeData& Data)
{
	Refresh();
}

void UBFFlaskViewModel::Refresh()
{
	const UAbilitySystemComponent* ASC = AbilitySystem.Get();
	const int32 NewCharges = ASC ? FMath::Max(0, FMath::FloorToInt32(ASC->GetNumericAttribute(ChargesAttribute))) : 0;
	const float MaxCharges = ASC && MaxChargesAttribute.IsValid() ? ASC->GetNumericAttribute(MaxChargesAttribute) : 0.f;
	UE_MVVM_SET_PROPERTY_VALUE(Charges, NewCharges);
	UTexture2D* NewIcon = IconSettings ? IconSettings->GetIcon(BFFlaskRules::GetFill(static_cast<float>(NewCharges), MaxCharges)) : nullptr;
	if (Icon != NewIcon)
	{
		Icon = NewIcon;
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(Icon);
	}
	UE_MVVM_SET_PROPERTY_VALUE(bHasCharges, BFFlaskRules::HasCharge(static_cast<float>(NewCharges)));
	const FText NewText = FText::AsNumber(NewCharges);
	if (!ChargesText.EqualTo(NewText))
	{
		ChargesText = NewText;
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(ChargesText);
	}
}
