#pragma once

#include "AbilitySystemComponent.h"
#include "Input/BFInputBuffer.h"
#include "Input/BFInputBufferRules.h"
#include "BFAbilitySystemComponent.generated.h"

class UAnimSequenceBase;
class UBFAbilitySystemComponent;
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

USTRUCT()
struct FBFInputBufferTickFunction : public FTickFunction
{
	GENERATED_BODY()

	UBFAbilitySystemComponent* Target = nullptr;

	virtual void ExecuteTick(float DeltaTime, ELevelTick TickType, ENamedThreads::Type CurrentThread, const FGraphEventRef& MyCompletionGraphEvent) override;
	virtual FString DiagnosticMessage() override;
	virtual FName DiagnosticContext(bool bDetailed) override;
};

template<>
struct TStructOpsTypeTraits<FBFInputBufferTickFunction> : public TStructOpsTypeTraitsBase2<FBFInputBufferTickFunction>
{
	enum
	{
		WithCopy = false
	};
};

UCLASS(ClassGroup = AbilitySystem, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	UBFAbilitySystemComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	FGameplayAbilitySpecHandle GrantAbility(const FBFAbilityGrant& Grant, const UObject* SourceObject = nullptr);

	void AbilityInputTagPressed(const FGameplayTag& InputTag);
	void AbilityInputTagReleased(const FGameplayTag& InputTag);
	bool CanActivateAbilityBoundToInputTag(const FGameplayTag& InputTag) const;

	void SetInputBufferSeconds(float Seconds) { InputBufferSeconds = Seconds; }
	float GetInputBufferSeconds() const { return InputBufferSeconds; }
	const TOptional<FBFBufferedInput>& GetBufferedInput() const { return InputBuffer.GetStored(); }
	double GetBufferedInputSecondsLeft() const;
	void FlushInputBuffer();
	void FlushInputBufferBefore(FTickFunction& TickFunction);
	void ClearInputBuffer();
	// Takes the buffered press if it waits for a cancel window and is bound to the ability, so the ability runs it itself.
	bool TakeInputHeldForCancelWindow(FGameplayAbilitySpecHandle Handle);

	// Runs a GameplayCue on this ASC's avatar on this machine only. Nothing is replicated or predicted.
	void ExecuteGameplayCueLocal(const FGameplayTag& GameplayCueTag, const FGameplayCueParameters& GameplayCueParameters) const;

	void SetStaminaCostWaivedByDefault(bool bWaived) { bStaminaCostWaivedByDefault = bWaived; }
	bool IsStaminaCostWaived() const;

	void OpenMontageWindow(int32 MontageInstanceID, const FGameplayTag& Tag);
	void CloseMontageWindow(int32 MontageInstanceID, const FGameplayTag& Tag);
	void CloseMontageInstanceWindows(int32 MontageInstanceID);
	void CloseAllMontageWindows();
	void OpenMontageWindowsAt(const UAnimSequenceBase& Montage, float Position, int32 MontageInstanceID);
	bool IsMontageWindowOpen(int32 MontageInstanceID, const FGameplayTag& Tag) const;
#if WITH_DEV_AUTOMATION_TESTS
	const TArray<TPair<int32, FGameplayTag>>& GetOpenMontageWindowsForTest() const { return OpenMontageWindows; }
#endif

protected:
	virtual void RegisterComponentTickFunctions(bool bRegister) override;

private:
	TArray<FGameplayAbilitySpecHandle> FindSpecsBoundToInputTag(const FGameplayTag& InputTag) const;
	FBFInputCancelPolicy GetInputCancelPolicy(TConstArrayView<FGameplayAbilitySpecHandle> Handles) const;
	bool CanPayInputCost(TConstArrayView<FGameplayAbilitySpecHandle> Handles) const;
	EBFBufferedInputDecision DecideInput(TConstArrayView<FGameplayAbilitySpecHandle> Handles) const;
	void PressBoundAbilities(TConstArrayView<FGameplayAbilitySpecHandle> Handles);
	void ReleaseBoundAbilities(TConstArrayView<FGameplayAbilitySpecHandle> Handles);
	double GetInputBufferNow() const;
	bool IsDead() const;

	UPROPERTY()
	FBFInputBufferTickFunction InputBufferTick;

	FBFInputBuffer InputBuffer;
	float InputBufferSeconds = 0.f;
	bool bStaminaCostWaivedByDefault = false;

	TArray<TPair<int32, FGameplayTag>> OpenMontageWindows;
};
