#pragma once

#include "AbilitySystem/BFGameplayAbility.h"
#include "Animation/AnimMontage.h"
#include "BFFlaskAbility.generated.h"

class UGameplayEffect;
struct FBranchingPointNotifyPayload;

UCLASS()
class BOSSFIGHT_API UBFFlaskAbility : public UBFGameplayAbility
{
	GENERATED_BODY()

public:
	UBFFlaskAbility();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual bool CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	TObjectPtr<UAnimMontage> FlaskMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	FName HealNotifyName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	TSubclassOf<UGameplayEffect> HealEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	TSubclassOf<UGameplayEffect> ChargeCostEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	FMontageBlendSettings ChainBlendIn;

	// Blend used when a move, attack, guard, dodge or hit cancels the drink. The montage's own blend out is only for a drink that plays out.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	FAlphaBlendArgs CancelBlendOut;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask", meta = (Categories = "State"))
	FGameplayTagContainer FlaskCancelWindowActionTags;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask", meta = (Categories = "State"))
	FGameplayTagContainer MontageWindowTags;

	TOptional<float> FindHealMontagePosition() const;
	int32 GetDrinkCount() const { return DrinkCount; }
	bool IsChainQueued() const { return bChainQueued; }

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	float GetFlaskCharges() const;
	bool PlayDrink(float StartPosition, const FMontageBlendSettings* BlendIn);
	void Heal(const TCHAR* Trigger);
	void CloseOwnMontageWindows();
	void BindMontageEvents(UAnimInstance& AnimInstance);
	void UnbindMontageEvents();
	void OnMontageBlendingOut(UAnimMontage* Montage, bool bInterrupted, int32 Generation);
	void OnChainWindowChanged(const FGameplayTag Tag, int32 NewCount);

	UFUNCTION()
	void OnMontageNotifyBegin(FName NotifyName, const FBranchingPointNotifyPayload& Payload);

	TWeakObjectPtr<UAnimInstance> BoundAnimInstance;
	int32 MontageInstanceID = INDEX_NONE;
	int32 MontageGeneration = 0;
	int32 DrinkCount = 0;
	bool bHealedThisDrink = false;
	bool bChainQueued = false;
	FDelegateHandle ChainWindowHandle;
};
