#include "Boss/BFBossVoiceRules.h"

namespace
{
	float RollGap(const UBFBossVoiceSettings& Settings, FRandomStream& Random)
	{
		return Random.FRandRange(Settings.IdleGapSeconds.Min, Settings.IdleGapSeconds.Max);
	}
}

bool BFBossVoiceRules::Interrupts(EBFBossVoice Starting, EBFBossVoice Sounding)
{
	return Starting >= Sounding;
}

FBFBossIdleVoiceState BFBossVoiceRules::Begin(const UBFBossVoiceSettings& Settings, FRandomStream& Random)
{
	FBFBossIdleVoiceState State;
	State.SecondsLeft = RollGap(Settings, Random);
	return State;
}

EBFBossIdleVoiceChange BFBossVoiceRules::Advance(FBFBossIdleVoiceState& State, const UBFBossVoiceSettings& Settings, bool bFree, float DeltaSeconds, FRandomStream& Random)
{
	State.SecondsLeft = FMath::Max(State.SecondsLeft - DeltaSeconds, 0.f);
	State.FreeSeconds = bFree ? State.FreeSeconds + DeltaSeconds : 0.f;
	if (State.Sounding != INDEX_NONE)
	{
		if (bFree && State.SecondsLeft > 0.f)
		{
			return EBFBossIdleVoiceChange::None;
		}
		State.Last = State.Sounding;
		State.Sounding = INDEX_NONE;
		State.SecondsLeft = RollGap(Settings, Random);
		return EBFBossIdleVoiceChange::Stop;
	}
	if (!bFree || State.SecondsLeft > 0.f || State.FreeSeconds < Settings.SettleSeconds)
	{
		return EBFBossIdleVoiceChange::None;
	}
	const int32 Next = ChooseIdleVoice(Settings.IdleVoices, State.Last, Random.FRand());
	if (Next == INDEX_NONE)
	{
		return EBFBossIdleVoiceChange::None;
	}
	State.Sounding = Next;
	State.SecondsLeft = Settings.IdleVoices[Next].Seconds;
	return EBFBossIdleVoiceChange::Start;
}

int32 BFBossVoiceRules::ChooseIdleVoice(TConstArrayView<FBFBossIdleVoice> Voices, int32 Last, float Roll)
{
	const auto WeightOf = [Voices, Last](int32 Index) { return Index == Last ? 0.f : FMath::Max(Voices[Index].Weight, 0.f); };
	float Total = 0.f;
	for (int32 Index = 0; Index < Voices.Num(); ++Index)
	{
		Total += WeightOf(Index);
	}
	int32 Chosen = INDEX_NONE;
	float Left = Roll * Total;
	for (int32 Index = 0; Index < Voices.Num() && (Chosen == INDEX_NONE || Left >= 0.f); ++Index)
	{
		const float Weight = WeightOf(Index);
		if (Weight > 0.f)
		{
			Chosen = Index;
			Left -= Weight;
		}
	}
	return Chosen;
}
