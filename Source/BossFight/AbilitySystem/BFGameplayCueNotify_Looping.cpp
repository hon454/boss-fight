#include "AbilitySystem/BFGameplayCueNotify_Looping.h"

#include "NiagaraComponent.h"

bool ABFGameplayCueNotify_Looping::WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Parameters)
{
	const bool bResult = Super::WhileActive_Implementation(Target, Parameters);
	for (UFXSystemComponent* Component : LoopingSpawnResults.FxSystemComponents)
	{
		if (Component && bSetRelativeTransform)
		{
			Component->SetRelativeLocationAndRotation(RelativeLocation, RelativeRotation);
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
