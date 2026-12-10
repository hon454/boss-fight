#pragma once

#include "AttributeSet.h"
#include "MVVMViewModelBase.h"
#include "BFFlaskViewModel.generated.h"

class UAbilitySystemComponent;
struct FOnAttributeChangeData;

UCLASS(BlueprintType)
class BOSSFIGHT_API UBFFlaskViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void Bind(UAbilitySystemComponent* InAbilitySystem, const FGameplayAttribute& InChargesAttribute);
	void Unbind();

	int32 GetCharges() const { return Charges; }
	const FText& GetChargesText() const { return ChargesText; }

private:
	void OnChargesChanged(const FOnAttributeChangeData& Data);
	void Refresh();

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Flask", meta = (AllowPrivateAccess = true))
	int32 Charges = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Flask", meta = (AllowPrivateAccess = true))
	FText ChargesText;

	UPROPERTY()
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;

	FGameplayAttribute ChargesAttribute;
	FDelegateHandle ChargesChangedHandle;
};
