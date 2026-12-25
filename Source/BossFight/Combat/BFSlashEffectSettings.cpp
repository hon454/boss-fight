#include "Combat/BFSlashEffectSettings.h"

#include "Character/BFPlayerCharacter.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

const FBFSlashEffects& UBFSlashEffectSettings::SelectEffects(const AActor* Target) const
{
	return Cast<ABFPlayerCharacter>(Target) ? PlayerEffects : BossEffects;
}

#if WITH_EDITOR
EDataValidationResult UBFSlashEffectSettings::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Result = Super::IsDataValid(Context);
	for (const FBFSlashEffects* Effects : { &BossEffects, &PlayerEffects })
	{
		if (!Effects->BloodSystem)
		{
			Context.AddError(FText::FromString(TEXT("A cut has no blood system")));
		}
	}
	return Context.GetNumErrors() > 0 ? EDataValidationResult::Invalid : Result;
}
#endif
