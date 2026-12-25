#pragma once

#include "AbilitySystem/BFGameplayAbility.h"
#include "Animation/AnimMontage.h"
#include "BFFlaskAbility.generated.h"

class UBFAbilityTask_PlayMontageWithWindows;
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

	// A chain drink plays the montage again from this notify, before the heal notify.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	FName ChainRewindNotifyName;

	// At this notify a press the input buffer held through State.InputWindow.Flask chains the drink. A notify fires at its montage
	// position however long the frame is; a press after it waits for State.CancelWindow.Flask and draws the bottle again.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	FName ChainOpenNotifyName;

	// The hand stands still at the mouth at both notifies, so the change of clips starts from rest.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	FName ChainMotionJoinNotifyName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	FName ChainMotionLeaveNotifyName;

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

	TOptional<float> FindHealMontagePosition() const;
	TOptional<float> FindChainRewindMontagePosition() const;
	TOptional<float> FindChainOpenMontagePosition() const;
	TOptional<float> FindChainMotionJoinMontagePosition() const;
	TOptional<float> FindChainMotionLeaveMontagePosition() const;
	int32 GetDrinkCount() const { return DrinkCount; }
	bool ShouldShowChainMotion() const;
	static const UBFFlaskAbility* FindActive(const UAbilitySystemComponent& ASC);

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

private:
	float GetFlaskCharges() const;
	bool IsFlaskInHand() const;
	TOptional<float> FindNotifyMontagePosition(FName NotifyName) const;
	bool PlayDrink(float StartPosition, const FMontageBlendSettings* BlendIn);
	void RunPress(bool bHeldBeforeChainOpen, float UsedThisFrame);
	void ChainHeldPress();
	void Heal(const TCHAR* Trigger);
	void ExecuteHealCue(UAbilitySystemComponent& ASC) const;
	void EndDrinkTask();
	int32 GetDrinkInstanceID() const;
	void BindMontageNotifies(UAnimInstance& AnimInstance);
	void UnbindMontageNotifies();

	UFUNCTION()
	void OnDrinkBlendOut();

	UFUNCTION()
	void OnDrinkInterrupted();

	UFUNCTION()
	void OnMontageNotifyBegin(FName NotifyName, const FBranchingPointNotifyPayload& Payload);

	UPROPERTY()
	TObjectPtr<UBFAbilityTask_PlayMontageWithWindows> DrinkTask;

	TWeakObjectPtr<UAnimInstance> BoundAnimInstance;
	int32 DrinkCount = 0;
	bool bHealedThisDrink = false;
	bool bChainedDrink = false;
};
