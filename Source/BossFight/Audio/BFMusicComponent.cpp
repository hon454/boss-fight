#include "Audio/BFMusicComponent.h"

#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Audio/BFMusicSettings.h"
#include "AudioParameter.h"
#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Components/AudioComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Sound/SoundWave.h"

namespace BFMusicData
{
	// The inputs of MS_Music (build_music.py).
	const FName WaveInput(TEXT("Wave"));
	const FName LoopStartInput(TEXT("LoopStart"));
	const FName LoopLengthInput(TEXT("LoopLength"));
	const FName FadeInSecondsInput(TEXT("FadeInSeconds"));
	const FName GainInput(TEXT("Gain"));
	const FName GainSecondsInput(TEXT("GainSeconds"));
	// The gain reaches the sound a few audio buffers after the stop was asked for.
	constexpr float StopMarginSeconds = 0.1f;

	// Until the sound ends, the game instance keeps it from the garbage collection of a map load, which would cut it.
	void KeepThroughMapLoad(UGameInstance* GameInstance, UAudioComponent& Music)
	{
		if (GameInstance)
		{
			GameInstance->RegisterReferencedObject(&Music);
			Music.OnAudioFinishedNative.AddWeakLambda(GameInstance, [GameInstance](UAudioComponent* Finished) { GameInstance->UnregisterReferencedObject(Finished); });
		}
	}
}

UBFMusicComponent::UBFMusicComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bTickEvenWhenPaused = true;
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UBFMusicComponent::BeginPlay()
{
	Super::BeginPlay();
	if (UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>())
	{
		FightFlow->OnBossDefeated.AddWeakLambda(this, [this](ABFBossCharacter&) { Refresh(); });
		FightFlow->OnRetryStarted.AddWeakLambda(this, [this](int32) { Refresh(); });
		FightFlow->OnFightLeft.AddUObject(this, &ThisClass::Refresh);
	}
}

void UBFMusicComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	const bool bGameEnds = EndPlayReason == EEndPlayReason::EndPlayInEditor || EndPlayReason == EEndPlayReason::Quit;
	if (!bGameEnds)
	{
		SetCue(EBFMusicCue::None);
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

void UBFMusicComponent::Leave()
{
	bLeaving = true;
	Refresh();
}

void UBFMusicComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Refresh();
}

FBFMusicQuery UBFMusicComponent::MakeQuery() const
{
	const UWorld* World = GetWorld();
	const UBFFightFlowSubsystem* FightFlow = World->GetSubsystem<UBFFightFlowSubsystem>();
	const UAbilitySystemComponent* PlayerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(UGameplayStatics::GetPlayerPawn(World, 0));
	FBFMusicQuery Query;
	Query.bOnTitle = bOnTitle;
	for (TActorIterator<ABFBossCharacter> It(World); FightFlow && It && !Query.bFightOn; ++It)
	{
		Query.bFightOn = FightFlow->HasFightBegun(**It);
	}
	Query.bLeaving = bLeaving || (FightFlow && FightFlow->IsLeavingFight());
	Query.bPlayerDead = PlayerASC && PlayerASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead);
	Query.bBossDefeated = FightFlow && FightFlow->IsBossDefeated();
	Query.bPaused = World->IsPaused();
	return Query;
}

void UBFMusicComponent::Refresh()
{
	SetCue(BFMusicRules::Decide(MakeQuery()));
}

void UBFMusicComponent::SetCue(EBFMusicCue NewCue)
{
	if (!Settings)
	{
		return;
	}
	const EBFMusicCue OldCue = Cue;
	Cue = NewCue;
	if (!BFMusicRules::IsPlaying(Cue))
	{
		if (Cue != OldCue)
		{
			End();
		}
		return;
	}
	const float Volume = BFMusicRules::GetVolume(Cue, *Settings);
	if (!BFMusicRules::IsPlaying(OldCue))
	{
		Start(Volume);
	}
	else if (Volume != SentVolume)
	{
		ChangeVolume(Volume, BFMusicRules::GetFadeSeconds(Cue, *Settings));
	}
}

// A UI sound, so it goes on in a paused game.
void UBFMusicComponent::Start(float Volume)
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
			FAudioParameter(BFMusicData::WaveInput, Settings->Wave.Get()),
			FAudioParameter(BFMusicData::LoopStartInput, Settings->LoopStartSeconds),
			FAudioParameter(BFMusicData::LoopLengthInput, Settings->LoopSeconds),
			FAudioParameter(BFMusicData::FadeInSecondsInput, Settings->FadeInSeconds),
			FAudioParameter(BFMusicData::GainInput, Volume)
		});
		Music->Play();
	}
	UE_LOG(LogBossFight, Log, TEXT("BFMusic starts %s volume=%.3f fade_in=%.3f playing=%d time=%.4f"), *GetNameSafe(Settings->Wave), Volume, Settings->FadeInSeconds, Music && Music->IsPlaying() ? 1 : 0, GetWorld()->GetTimeSeconds());
}

void UBFMusicComponent::ChangeVolume(float Volume, float Seconds)
{
	SentVolume = Volume;
	if (IsValid(Music))
	{
		Music->SetParameters({ FAudioParameter(BFMusicData::GainSecondsInput, Seconds), FAudioParameter(BFMusicData::GainInput, Volume) });
	}
	UE_LOG(LogBossFight, Log, TEXT("BFMusic volume=%.3f seconds=%.3f paused=%d time=%.4f"), Volume, Seconds, GetWorld()->IsPaused() ? 1 : 0, GetWorld()->GetTimeSeconds());
}

// On the way to another map the MetaSound fades: the map's load holds the audio component's own fade still. At a fight's end the component
// fades: a death can come during the victory's fade and has to shorten it, and the MetaSound cannot aim at the same gain anew. Nor can
// UAudioComponent::FadeOut, which ignores a second fade to silence.
void UBFMusicComponent::End()
{
	if (!IsValid(Music) || !Music->IsPlaying())
	{
		return;
	}
	const float Seconds = BFMusicRules::GetFadeSeconds(Cue, *Settings);
	UE_LOG(LogBossFight, Log, TEXT("BFMusic ends cue=%d seconds=%.3f time=%.4f"), static_cast<int32>(Cue), Seconds, GetWorld()->GetTimeSeconds());
	if (Cue == EBFMusicCue::None)
	{
		BFMusicData::KeepThroughMapLoad(GetWorld()->GetGameInstance(), *Music);
		ChangeVolume(0.f, Seconds);
		Music->StopDelayed(Seconds + BFMusicData::StopMarginSeconds);
	}
	else
	{
		Music->AdjustVolume(Seconds, 0.f);
	}
}
