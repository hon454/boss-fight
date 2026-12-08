#pragma once

#include "AbilitySystem/BFGameplayAbility.h"
#include "Character/BFDodgeRollDirection.h"
#include "BFDodgeAbility.generated.h"

class UAnimMontage;

UCLASS()
class BOSSFIGHT_API UBFDodgeAbility : public UBFGameplayAbility
{
	GENERATED_BODY()

public:
	UBFDodgeAbility();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge")
	TObjectPtr<UAnimMontage> DodgeMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge")
	bool bTurnToMoveInput = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge")
	TMap<EBFDodgeRollDirection, TObjectPtr<UAnimMontage>> LockOnDodgeRollMontages;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dodge", meta = (Categories = "State"))
	FGameplayTagContainer MontageWindowTags;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	UAnimMontage* PrepareDodge(AActor& Avatar) const;
	UAnimMontage* PrepareLockOnDodgeRoll(class ABFPlayerCharacter& Player) const;
	void TurnToMoveInput(AActor& Avatar) const;
	bool CanStartFromOwnedTags(const FGameplayAbilityActorInfo* ActorInfo) const;
	void ClearMontageWindowTags() const;
	void OpenMontageWindowsAtStart(const UAnimMontage& Montage);
	void CloseOwnMontageWindows();

	UFUNCTION()
	void OnMontageEnded();

	int32 MontageInstanceID = INDEX_NONE;
};
