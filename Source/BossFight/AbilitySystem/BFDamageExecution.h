#pragma once

#include "GameplayEffectExecutionCalculation.h"
#include "BFDamageExecution.generated.h"

UCLASS()
class BOSSFIGHT_API UBFDamageExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:
	UBFDamageExecution();

	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams, FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;
};
