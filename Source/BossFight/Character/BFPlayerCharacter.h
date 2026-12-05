#pragma once

#include "Character/BFCharacterBase.h"
#include "BFPlayerCharacter.generated.h"

class UBFCombatAttributeSet;
class UBFPlayerAttributeSet;
class UBFInputConfig;
class UInputMappingContext;

UCLASS()
class BOSSFIGHT_API ABFPlayerCharacter : public ABFCharacterBase
{
	GENERATED_BODY()

public:
	ABFPlayerCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void NotifyControllerChanged() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<const UBFInputConfig> InputConfig;

private:
	void InputTagPressed(FGameplayTag InputTag);
	void InputTagReleased(FGameplayTag InputTag);

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UBFCombatAttributeSet> CombatAttributes;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UBFPlayerAttributeSet> PlayerAttributes;
};
