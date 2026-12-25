#include "Combat/BFGameplayCueNotify_Slash.h"

#include "BossFight.h"
#include "Combat/BFSlashEffectSettings.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

bool UBFGameplayCueNotify_Slash::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const
{
	const bool bResult = Super::OnExecute_Implementation(Target, Parameters);
	const AActor* Attacker = Parameters.GetInstigator();
	if (!Target || !Attacker || !Settings)
	{
		return bResult;
	}

	const FBFSlashEffects& Effects = Settings->SelectEffects(Target);
	const FVector Cut = BFSlashEffectRules::GetCutDirection(Parameters.EffectContext.GetHitResult(), Attacker->GetActorForwardVector());
	const FTransform Place = BFSlashEffectRules::PlaceEffect(Parameters.Location, Cut, Attacker->GetActorLocation(), Target->GetActorLocation(), Effects.Placement);
	const auto Spawn = [Target, &Place](UNiagaraSystem* System) -> UNiagaraComponent*
	{
		return System ? UNiagaraFunctionLibrary::SpawnSystemAtLocation(Target, System, Place.GetLocation(), Place.Rotator(), FVector::OneVector, true, false) : nullptr;
	};
	if (UNiagaraComponent* Hit = Spawn(Effects.HitSystem))
	{
		Hit->SetVariableLinearColor(TEXT("User.Color"), Effects.HitColor);
		Hit->SetVariableFloat(TEXT("User.Size"), Effects.HitSize);
		Hit->SetVariableFloat(TEXT("User.Lifetime"), Effects.HitLifetime);
		Hit->Activate(true);
	}
	if (UNiagaraComponent* Blood = Spawn(Effects.BloodSystem))
	{
		Blood->SetVariableFloat(TEXT("User.Seed"), FMath::FRand());
		Blood->SetVariableFloat(TEXT("User.Scale"), Effects.BloodScale);
		Blood->SetTranslucentSortPriority(Effects.BloodSortPriority);
		Blood->Activate(true);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFSlashEffect target=%s hit=%s blood=%s place=%s cut=%s direction=%s frame=%llu"), *Target->GetName(), *GetNameSafe(Effects.HitSystem), *GetNameSafe(Effects.BloodSystem),
		*Place.GetLocation().ToCompactString(), *Cut.ToCompactString(), *Place.GetUnitAxis(EAxis::X).ToCompactString(), GFrameCounter);
	return bResult;
}

#if WITH_EDITOR
EDataValidationResult UBFGameplayCueNotify_Slash::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Result = Super::IsDataValid(Context);
	if (!Settings)
	{
		Context.AddError(FText::FromString(TEXT("The cue has no effect settings")));
	}
	return Context.GetNumErrors() > 0 ? EDataValidationResult::Invalid : Result;
}
#endif
