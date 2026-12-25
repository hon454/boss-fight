#include "Audio/BFBattleMusicComponent.h"

#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Audio/BFBattleMusicSettings.h"
#include "AudioParameter.h"
#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Sound/SoundWave.h"

namespace BFBattleMusicData
{
	// The inputs of MS_Music (build_battle_music.py).
	const FName WaveInput(TEXT("Wave"));
	const FName LoopStartInput(TEXT("LoopStart"));
	const FName LoopLengthInput(TEXT("LoopLength"));
	const FName GainInput(TEXT("Gain"));
	const FName GainSecondsInput(TEXT("GainSeconds"));
	// The gain reaches the sound a few audio buffers after the stop was asked for.
	constexpr float StopMarginSeconds = 0.1f;
}

UBFBattleMusicComponent::UBFBattleMusicComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UBFBattleMusicComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>())
	{
		FightFlow->OnBossDefeated.AddWeakLambda(this, [this](ABFBossCharacter&) { Refresh(); });
		FightFlow->OnRetryStarted.AddWeakLambda(this, [this](int32) { Refresh(); });
		FightFlow->OnFightLeft.AddUObject(this, &ThisClass::Refresh);
	}
}

void UBFBattleMusicComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	const bool bGameEnds = EndPlayReason == EEndPlayReason::EndPlayInEditor || EndPlayReason == EEndPlayReason::Quit;
	if (!bGameEnds)
	{
		SetCue(EBFBattleMusicCue::None);
	}
	else if (IsValid(Music))
	{
		Music->Stop();
	}
	if (UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>())
	{
		FightFlow->OnBossDefeated.RemoveAll(this);
		FightFlow->OnRetryStarted.RemoveAll(this);
		FightFlow->OnFightLeft.RemoveAll(this);
	}
	Super::EndPlay(EndPlayReason);
}

void UBFBattleMusicComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Refresh();
}

FBFBattleMusicQuery UBFBattleMusicComponent::MakeQuery() const
{
	const UWorld* World = GetWorld();
	const UBFFightFlowSubsystem* FightFlow = World->GetSubsystem<UBFFightFlowSubsystem>();
	const UAbilitySystemComponent* PlayerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(UGameplayStatics::GetPlayerPawn(World, 0));
	FBFBattleMusicQuery Query;
	for (TActorIterator<ABFBossCharacter> It(World); FightFlow && It && !Query.bFightOn; ++It)
	{
		Query.bFightOn = FightFlow->HasFightBegun(**It);
	}
	Query.bLeaving = FightFlow && FightFlow->IsLeavingFight();
	Query.bPlayerDead = PlayerASC && PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead);
	Query.bBossDefeated = FightFlow && FightFlow->IsBossDefeated();
	Query.bPaused = World->IsPaused();
	return Query;
}

void UBFBattleMusicComponent::Refresh()
{
	SetCue(BFBattleMusicRules::Decide(MakeQuery()));
}

void UBFBattleMusicComponent::SetCue(EBFBattleMusicCue NewCue)
{
	if (!Settings)
	{
		return;
	}
	const EBFBattleMusicCue OldCue = Cue;
	Cue = NewCue;
	if (!BFBattleMusicRules::IsPlaying(Cue))
	{
		if (Cue != OldCue)
		{
			End();
		}
		return;
	}
	const float Volume = BFBattleMusicRules::GetVolume(Cue, *Settings);
	if (!BFBattleMusicRules::IsPlaying(OldCue))
	{
		Start(Volume);
	}
	else if (Volume != SentVolume)
	{
		ChangeVolume(Volume, BFBattleMusicRules::GetFadeSeconds(Cue, *Settings));
	}
}

// A UI sound, so it goes on in a paused game.
void UBFBattleMusicComponent::Start(float Volume)
{
	if (IsValid(Music))
	{
		Music->Stop();
	}
	constexpr bool bPersistAcrossLevelTransition = true;
	Music = UGameplayStatics::CreateSound2D(this, Settings->Sound, 1.f, 1.f, 0.f, nullptr, bPersistAcrossLevelTransition);
	SentVolume = Volume;
	if (Music)
	{
		Music->SetParameters({
			FAudioParameter(BFBattleMusicData::WaveInput, Settings->Wave.Get()),
			FAudioParameter(BFBattleMusicData::LoopStartInput, Settings->LoopStartSeconds),
			FAudioParameter(BFBattleMusicData::LoopLengthInput, Settings->LoopSeconds),
			FAudioParameter(BFBattleMusicData::GainInput, Volume)
		});
		Music->Play();
	}
	UE_LOG(LogBossFight, Log, TEXT("BFMusic starts %s volume=%.3f playing=%d time=%.4f"), *GetNameSafe(Settings->Wave), Volume, Music && Music->IsPlaying() ? 1 : 0, GetWorld()->GetTimeSeconds());
}

void UBFBattleMusicComponent::ChangeVolume(float Volume, float Seconds)
{
	SentVolume = Volume;
	if (IsValid(Music))
	{
		Music->SetParameters({ FAudioParameter(BFBattleMusicData::GainSecondsInput, Seconds), FAudioParameter(BFBattleMusicData::GainInput, Volume) });
	}
	UE_LOG(LogBossFight, Log, TEXT("BFMusic volume=%.3f seconds=%.3f paused=%d time=%.4f"), Volume, Seconds, GetWorld()->IsPaused() ? 1 : 0, GetWorld()->GetTimeSeconds());
}

// On the way to the title the MetaSound fades: the map's load holds the audio component's own fade still. At a fight's end the component
// fades: a death can come during the victory's fade and has to shorten it, and the MetaSound cannot aim at the same gain anew. Nor can
// UAudioComponent::FadeOut, which ignores a second fade to silence.
void UBFBattleMusicComponent::End()
{
	if (!IsValid(Music) || !Music->IsPlaying())
	{
		return;
	}
	const float Seconds = BFBattleMusicRules::GetFadeSeconds(Cue, *Settings);
	UE_LOG(LogBossFight, Log, TEXT("BFMusic ends cue=%d seconds=%.3f time=%.4f"), static_cast<int32>(Cue), Seconds, GetWorld()->GetTimeSeconds());
	if (Cue == EBFBattleMusicCue::None)
	{
		ChangeVolume(0.f, Seconds);
		Music->StopDelayed(Seconds + BFBattleMusicData::StopMarginSeconds);
	}
	else
	{
		Music->AdjustVolume(Seconds, 0.f);
	}
}
