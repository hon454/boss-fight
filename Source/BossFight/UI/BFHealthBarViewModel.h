#pragma once

#include "AttributeSet.h"
#include "MVVMViewModelBase.h"
#include "UI/BFHealthBarRules.h"
#include "BFHealthBarViewModel.generated.h"

class UAbilitySystemComponent;
class UBFHealthBarSettings;
struct FOnAttributeChangeData;

UCLASS(BlueprintType)
class BOSSFIGHT_API UBFHealthBarViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void Bind(UAbilitySystemComponent* InAbilitySystem, const FGameplayAttribute& InCurrentAttribute, const FGameplayAttribute& InMaxAttribute, const UBFHealthBarSettings* InSettings);
	void Unbind();
	void Tick(float DeltaSeconds);

	float GetFillPercent() const { return FillPercent; }
	float GetDelayedFillPercent() const { return DelayedFillPercent; }
	float GetBarLength() const { return BarLength; }
	float GetBarHeight() const { return BarHeight; }

private:
	void OnCurrentChanged(const FOnAttributeChangeData& Data);
	void OnMaxChanged(const FOnAttributeChangeData& Data);
	void Refresh();
	void SetDelayedFill(const FBFDelayedFill& NewDelayed);

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Health Bar", meta = (AllowPrivateAccess = true))
	float FillPercent = 1.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Health Bar", meta = (AllowPrivateAccess = true))
	float DelayedFillPercent = 1.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Health Bar", meta = (AllowPrivateAccess = true))
	float BarLength = 0.f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "Health Bar", meta = (AllowPrivateAccess = true))
	float BarHeight = 0.f;

	UPROPERTY()
	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY()
	TObjectPtr<const UBFHealthBarSettings> Settings;

	FGameplayAttribute CurrentAttribute;
	FGameplayAttribute MaxAttribute;
	FDelegateHandle CurrentChangedHandle;
	FDelegateHandle MaxChangedHandle;
	FBFDelayedFill Delayed;
};
