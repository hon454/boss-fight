#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BFInputConfig.generated.h"

class UInputAction;

USTRUCT(BlueprintType)
struct FBFInputTagMapping
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<const UInputAction> InputAction;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (Categories = "InputTag"))
	FGameplayTag InputTag;
};

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFInputConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	const UInputAction* FindNativeInputAction(const FGameplayTag& InputTag) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (TitleProperty = "InputTag"))
	TArray<FBFInputTagMapping> AbilityInputMappings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (TitleProperty = "InputTag"))
	TArray<FBFInputTagMapping> NativeInputMappings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (ClampMin = 0.0, Units = "s"))
	float DodgeLongPressSeconds = 0.f;
};
