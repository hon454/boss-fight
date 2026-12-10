#pragma once

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimMontage.h"
#include "BFAbilityTask_PlayMontageWithWindows.generated.h"

class UBFAbilitySystemComponent;

UCLASS()
class BOSSFIGHT_API UBFAbilityTask_PlayMontageWithWindows : public UAbilityTask_PlayMontageAndWait
{
	GENERATED_BODY()

public:
	static UBFAbilityTask_PlayMontageWithWindows* PlayMontageWithWindows(UGameplayAbility* OwningAbility, FName TaskInstanceName, UAnimMontage* MontageToPlay, float Rate = 1.f,
		FName StartSection = NAME_None, bool bStopWhenAbilityEnds = true, float AnimRootMotionTranslationScale = 1.f, float StartTimeSeconds = 0.f, bool bAllowInterruptAfterBlendOut = false);

	// Plays on the anim instance because UAbilitySystemComponent::PlayMontage takes no blend settings.
	static UBFAbilityTask_PlayMontageWithWindows* PlayMontageWithBlendSettings(UGameplayAbility* OwningAbility, FName TaskInstanceName, UAnimMontage* MontageToPlay,
		const FAlphaBlendArgs& BlendOut, const TOptional<FMontageBlendSettings>& BlendIn = {}, float StartTimeSeconds = 0.f);

	virtual void Activate() override;

	int32 GetMontageInstanceID() const { return MontageInstanceID; }

protected:
	virtual void OnDestroy(bool bInOwnerFinished) override;

private:
	bool PlayOnAnimInstance();
	void FindPlayedInstance();
	void BindInstanceEvents(FAnimMontageInstance& Instance);
	void UnbindInstanceEvents() const;
	void StopOwnInstance() const;
	UAnimInstance* GetAnimInstance() const;
	UBFAbilitySystemComponent* GetBFAbilitySystemComponent() const;

	void OnDirectBlendingOut(UAnimMontage* Montage, bool bInterrupted);
	void OnDirectEnded(UAnimMontage* Montage, bool bInterrupted);

	TOptional<FMontageBlendSettings> DirectBlendIn;
	FAlphaBlendArgs DirectBlendOut;
	bool bPlaysOnAnimInstance = false;
	int32 MontageInstanceID = INDEX_NONE;
};
