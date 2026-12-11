#include "UI/BFFlaskViewModel.h"

#include "AbilitySystem/BFFlaskRules.h"
#include "AbilitySystemComponent.h"

void UBFFlaskViewModel::Bind(UAbilitySystemComponent* InAbilitySystem, const FGameplayAttribute& InChargesAttribute)
{
	Unbind();
	AbilitySystem = InAbilitySystem;
	ChargesAttribute = InChargesAttribute;
	if (InAbilitySystem)
	{
		ChargesChangedHandle = InAbilitySystem->GetGameplayAttributeValueChangeDelegate(ChargesAttribute).AddUObject(this, &ThisClass::OnChargesChanged);
	}
	Refresh();
}

void UBFFlaskViewModel::Unbind()
{
	if (UAbilitySystemComponent* ASC = AbilitySystem.Get())
	{
		ASC->GetGameplayAttributeValueChangeDelegate(ChargesAttribute).Remove(ChargesChangedHandle);
	}
	AbilitySystem.Reset();
	ChargesChangedHandle.Reset();
}

void UBFFlaskViewModel::OnChargesChanged(const FOnAttributeChangeData& Data)
{
	Refresh();
}

void UBFFlaskViewModel::Refresh()
{
	const UAbilitySystemComponent* ASC = AbilitySystem.Get();
	const int32 NewCharges = ASC ? FMath::Max(0, FMath::FloorToInt32(ASC->GetNumericAttribute(ChargesAttribute))) : 0;
	UE_MVVM_SET_PROPERTY_VALUE(Charges, NewCharges);
	UE_MVVM_SET_PROPERTY_VALUE(bHasCharges, BFFlaskRules::HasCharge(static_cast<float>(NewCharges)));
	const FText NewText = FText::AsNumber(NewCharges);
	if (!ChargesText.EqualTo(NewText))
	{
		ChargesText = NewText;
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(ChargesText);
	}
}
