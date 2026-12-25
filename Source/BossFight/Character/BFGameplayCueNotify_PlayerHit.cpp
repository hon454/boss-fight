#include "Character/BFGameplayCueNotify_PlayerHit.h"

#include "Combat/BFAttackDefinition.h"
#include "GameFramework/Actor.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const FGameplayCueNotify_BurstEffects& UBFGameplayCueNotify_PlayerHit::SelectBurstEffects(const FGameplayCueParameters& Parameters) const
{
	const UBFAttackDefinition* Attack = Cast<UBFAttackDefinition>(Parameters.GetSourceObject());
	return Attack && Attack->Contact == EBFAttackContact::Slash ? SlashBurstEffects : BurstEffects;
}

bool UBFGameplayCueNotify_PlayerHit::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const
{
	FGameplayCueNotify_SpawnContext SpawnContext(Target ? Target->GetWorld() : GetWorld(), Target, Parameters);
	SpawnContext.SetDefaultSpawnCondition(&DefaultSpawnCondition);
	SpawnContext.SetDefaultPlacementInfo(&DefaultPlacementInfo);
	if (DefaultSpawnCondition.ShouldSpawn(SpawnContext))
	{
		FGameplayCueNotify_SpawnResult SpawnResult;
		SelectBurstEffects(Parameters).ExecuteEffects(SpawnContext, SpawnResult);
		OnBurst(Target, Parameters, SpawnResult);
	}
	return false;
}

#if WITH_EDITOR
EDataValidationResult UBFGameplayCueNotify_PlayerHit::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Result = Super::IsDataValid(Context);
	SlashBurstEffects.ValidateAssociatedAssets(this, TEXT("SlashBurstEffects"), Context);
	return Context.GetNumErrors() > 0 ? EDataValidationResult::Invalid : Result;
}
#endif
