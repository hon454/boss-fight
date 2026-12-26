#include "Boss/BFBossVoiceSettings.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

EDataValidationResult UBFBossVoiceSettings::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Inherited = Super::IsDataValid(Context);
	bool bValid = true;
	const auto Refuse = [&Context, &bValid](const FString& Reason)
	{
		Context.AddError(FText::FromString(Reason));
		bValid = false;
	};

	int32 Chosen = 0;
	for (int32 Index = 0; Index < IdleVoices.Num(); ++Index)
	{
		const FBFBossIdleVoice& Voice = IdleVoices[Index];
		Chosen += Voice.Weight > 0.f ? 1 : 0;
		if (!Voice.Cue.IsValid())
		{
			Refuse(FString::Printf(TEXT("Idle voice %d has no cue."), Index));
		}
		if (Voice.Seconds <= 0.f)
		{
			Refuse(FString::Printf(TEXT("Idle voice %d has no length."), Index));
		}
	}
	if (Chosen < 2)
	{
		Refuse(TEXT("Fewer than two idle voices have a weight above 0."));
	}
	if (IdleGapSeconds.Min < 0.f || IdleGapSeconds.Max < IdleGapSeconds.Min)
	{
		Refuse(TEXT("IdleGapSeconds is not an interval of times."));
	}
	return CombineDataValidationResults(Inherited, bValid ? EDataValidationResult::Valid : EDataValidationResult::Invalid);
}
#endif
