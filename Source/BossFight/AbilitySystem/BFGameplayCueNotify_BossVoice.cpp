#include "AbilitySystem/BFGameplayCueNotify_BossVoice.h"

#include "Boss/BFBossVoiceComponent.h"
#include "GameFramework/Actor.h"

void ABFGameplayCueNotify_BossVoice::FallSilent()
{
	RemoveLoopingEffects();
}

bool ABFGameplayCueNotify_BossVoice::WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Parameters)
{
	if (LatestStartSeconds > 0.f && Parameters.RawMagnitude > LatestStartSeconds)
	{
		return false;
	}
	UBFBossVoiceComponent* Turns = Target ? Target->FindComponentByClass<UBFBossVoiceComponent>() : nullptr;
	return Turns && Turns->TakeTurn(*this) && Super::WhileActive_Implementation(Target, Parameters);
}

bool ABFGameplayCueNotify_BossVoice::OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Parameters)
{
	if (UBFBossVoiceComponent* Turns = Target ? Target->FindComponentByClass<UBFBossVoiceComponent>() : nullptr)
	{
		Turns->EndTurn(*this);
	}
	return Super::OnRemove_Implementation(Target, Parameters);
}
