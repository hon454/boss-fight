#include "AbilitySystem/BFGameplayCueNotify_Looping.h"

#include "Boss/BFBossProjectileRules.h"
#include "NiagaraComponent.h"

bool ABFGameplayCueNotify_Looping::WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Parameters)
{
	const bool bResult = Super::WhileActive_Implementation(Target, Parameters);
	const TArray<TObjectPtr<UFXSystemComponent>>& Components = LoopingSpawnResults.FxSystemComponents;
	for (int32 Index = 0; Index < Components.Num(); ++Index)
	{
		UFXSystemComponent* Component = Components[Index];
		if (Component && bSetRelativeTransform)
		{
			const FVector Middle = RelativeRotation.Vector();
			const FVector Line = BFBossProjectileRules::FanDirection(Middle, FanSide, FanDegrees, Index, Components.Num());
			Component->SetRelativeLocationAndRotation(RelativeLocation, FQuat::FindBetweenNormals(Middle, Line) * RelativeRotation.Quaternion());
		}
		if (UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(Component))
		{
			for (const TPair<FName, float>& Parameter : NiagaraFloatParameters)
			{
				Niagara->SetVariableFloat(FName(*(TEXT("User.") + Parameter.Key.ToString())), Parameter.Value);
			}
		}
	}
	return bResult;
}

bool ABFGameplayCueNotify_Looping::OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Parameters)
{
	// The engine empties the list as it stops the effects.
	if (bParticlesEndAtOnce)
	{
		for (UFXSystemComponent* Component : LoopingSpawnResults.FxSystemComponents)
		{
			if (Component)
			{
				Component->DeactivateImmediate();
			}
		}
	}
	return Super::OnRemove_Implementation(Target, Parameters);
}
