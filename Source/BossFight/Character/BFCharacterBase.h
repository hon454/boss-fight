#pragma once

#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "GameplayEffectTypes.h"
#include "BFCharacterBase.generated.h"

class UBFAttackDefinition;
class UBFContactShadeComponent;
class UBFFootstepComponent;
class UGameplayEffect;

UCLASS(Abstract)
class BOSSFIGHT_API ABFCharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ABFCharacterBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	UBFAbilitySystemComponent* GetBFAbilitySystemComponent() const { return AbilitySystemComponent; }
	UBFFootstepComponent* GetFootstepComponent() const { return FootstepComponent; }
	UBFContactShadeComponent* GetContactShade() const { return ContactShade; }

	void InitializeAttributes(TConstArrayView<const UGameplayEffect*> Effects);

	virtual void PostInitializeComponents() override;
	virtual void PossessedBy(AController* NewController) override;

	virtual USceneComponent* GetHitShakeComponent() const;
	virtual bool IsGuardingAgainst(const AActor* Attacker, bool bFromAnySide) const;
	virtual void HandleGuardedHit(const UBFAttackDefinition& Attack, AActor* Attacker);
	// This character's blade has cut someone: the target lost HP to it and did not guard.
	virtual void HandleSlashLanded() {}

	void FillAllVitalsToMax();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities")
	TArray<TSubclassOf<UGameplayEffect>> StartupEffects;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Abilities")
	TArray<FBFAbilityGrant> StartupAbilities;

protected:
	virtual void BeginPlay() override;

	virtual void HandleDamaged(const FGameplayEffectContextHandle& Context, float Damage);
	virtual void HandleOutOfHP(const FGameplayEffectContextHandle& Context, float Damage);

private:
	void BindHPNotifications();
	void SendHPEvent(const FGameplayTag& EventTag, const FGameplayEffectContextHandle& Context, float Damage);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Abilities", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Footstep", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFFootstepComponent> FootstepComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Rendering", meta = (AllowPrivateAccess = true))
	TObjectPtr<UBFContactShadeComponent> ContactShade;
};
