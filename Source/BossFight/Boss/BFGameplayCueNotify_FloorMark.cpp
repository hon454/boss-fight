#include "Boss/BFGameplayCueNotify_FloorMark.h"

#include "Boss/BFFloorMarkSettings.h"
#include "Boss/BFFloorMarkSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

bool UBFGameplayCueNotify_FloorMark::OnExecute_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) const
{
	const bool bResult = Super::OnExecute_Implementation(Target, Parameters);
	UBFFloorMarkSubsystem* Marks = Target ? UWorld::GetSubsystem<UBFFloorMarkSubsystem>(Target->GetWorld()) : nullptr;
	if (Marks && FloorMarks)
	{
		Marks->HandleCue(*FloorMarks, GameplayCueTag, *Target, Parameters);
	}
	return bResult;
}

#if WITH_EDITOR
EDataValidationResult UBFGameplayCueNotify_FloorMark::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Result = Super::IsDataValid(Context);
	if (!FloorMarks)
	{
		Context.AddError(FText::FromString(TEXT("The cue has no settings of its floor marks")));
	}
	return Context.GetNumErrors() > 0 ? EDataValidationResult::Invalid : Result;
}
#endif
