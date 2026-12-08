#pragma once

#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "BFCharacterBase.generated.h"

class UGameplayEffect;

UCLASS(Abstract)
class BOSSFIGHT_API ABFCharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ABFCharacterBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	UBFAbilitySystemComponent* GetBFAbilitySystemComponent() const { return AbilitySystemComponent; }

	void InitializeAttributes(TConstArrayView<const UGameplayEffect*> Effects);

	virtual void PostInitializeComponents() override;
	virtual void PossessedBy(AController* NewController) override;

	virtual USceneComponent* GetHitShakeComponent() const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities")
	TArray<TSubclassOf<UGameplayEffect>> StartupEffects;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities")
	TArray<FBFAbilityGrant> StartupAbilities;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Abilities", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFAbilitySystemComponent> AbilitySystemComponent;
};
