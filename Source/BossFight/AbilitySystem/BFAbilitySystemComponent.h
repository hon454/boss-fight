#pragma once

#include "AbilitySystemComponent.h"
#include "BFAbilitySystemComponent.generated.h"

class UBFGameplayAbility;

USTRUCT(BlueprintType)
struct FBFAbilityGrant
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability")
	TSubclassOf<UBFGameplayAbility> Ability;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability", meta = (Categories = "InputTag"))
	FGameplayTag InputTag;
};

UCLASS(ClassGroup = AbilitySystem, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	FGameplayAbilitySpecHandle GrantAbility(const FBFAbilityGrant& Grant);

	void AbilityInputTagPressed(const FGameplayTag& InputTag);
	void AbilityInputTagReleased(const FGameplayTag& InputTag);

private:
	TArray<FGameplayAbilitySpecHandle> FindSpecsBoundToInputTag(const FGameplayTag& InputTag) const;
};
