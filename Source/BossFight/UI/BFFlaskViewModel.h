#pragma once

#include "AttributeSet.h"
#include "MVVMViewModelBase.h"
#include "BFFlaskViewModel.generated.h"

class UAbilitySystemComponent;
class UBFFlaskIconSettings;
class UTexture2D;
struct FOnAttributeChangeData;

UCLASS(BlueprintType)
class BOSSFIGHT_API UBFFlaskViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void Bind(UAbilitySystemComponent* InAbilitySystem, const FGameplayAttribute& InChargesAttribute, const FGameplayAttribute& InMaxChargesAttribute,
		const UBFFlaskIconSettings* InIconSettings);
	void Unbind();

	int32 GetCharges() const { return Charges; }
	const FText& GetChargesText() const { return ChargesText; }
	bool HasCharges() const { return bHasCharges; }
	UTexture2D* GetIcon() const { return Icon; }

private:
	void OnChargesChanged(const FOnAttributeChangeData& Data);
	void Refresh();

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Flask", meta = (AllowPrivateAccess = true))
	int32 Charges = 0;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Flask", meta = (AllowPrivateAccess = true))
	FText ChargesText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Flask", meta = (AllowPrivateAccess = true))
	bool bHasCharges = false;

	// The Flask icon for the current fill: full, half, quarter or empty.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Flask", meta = (AllowPrivateAccess = true))
	TObjectPtr<UTexture2D> Icon;

	UPROPERTY()
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY()
	TObjectPtr<const UBFFlaskIconSettings> IconSettings;

	FGameplayAttribute ChargesAttribute;
	FGameplayAttribute MaxChargesAttribute;
	FDelegateHandle ChargesChangedHandle;
	FDelegateHandle MaxChargesChangedHandle;
};
