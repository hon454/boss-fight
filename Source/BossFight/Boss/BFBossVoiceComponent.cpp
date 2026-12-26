#include "Boss/BFBossVoiceComponent.h"

#include "AbilitySystem/BFGameplayCueNotify_BossVoice.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameplayCueManager.h"
#include "Player/BFFightFlowSubsystem.h"

UBFBossVoiceComponent::UBFBossVoiceComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UBFBossVoiceComponent::BeginPlay()
{
	Super::BeginPlay();
	Random.GenerateNewSeed();
	if (const UBFBossVoiceSettings* Settings = GetSettings())
	{
		State = BFBossVoiceRules::Begin(*Settings, Random);
	}
}

void UBFBossVoiceComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	SetIdleCue(FGameplayTag());
	Super::EndPlay(EndPlayReason);
}

void UBFBossVoiceComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	const UBFBossVoiceSettings* Settings = GetSettings();
	const bool bFight = HasFightBegun();
	if (!Settings || (!bFight && State.Sounding == INDEX_NONE))
	{
		return;
	}
	const ABFBossCharacter* Boss = CastChecked<ABFBossCharacter>(GetOwner());
	switch (BFBossVoiceRules::Advance(State, *Settings, bFight && Boss->GetCombat()->CanWatchTarget(), DeltaTime, Random))
	{
	case EBFBossIdleVoiceChange::Start:
		SetIdleCue(Settings->IdleVoices[State.Sounding].Cue);
		break;
	case EBFBossIdleVoiceChange::Stop:
		SetIdleCue(FGameplayTag());
		break;
	default:
		break;
	}
}

bool UBFBossVoiceComponent::TakeTurn(ABFGameplayCueNotify_BossVoice& Cue)
{
	const TOptional<EBFBossVoice> Sounding = GetVoice();
	const bool bTaken = !Sounding || BFBossVoiceRules::Interrupts(Cue.Voice, *Sounding);
	UE_LOG(LogBossFight, Log, TEXT("BFBossVoice turn voice=%s sounding=%s taken=%d frame=%llu time=%.4f"), *UEnum::GetValueAsString(Cue.Voice), Sounding ? *UEnum::GetValueAsString(*Sounding) : TEXT("None"),
		bTaken ? 1 : 0, GFrameCounter, GetWorld()->GetTimeSeconds());
	if (bTaken)
	{
		if (Sounding)
		{
			Turn->FallSilent();
		}
		Turn = &Cue;
	}
	return bTaken;
}

void UBFBossVoiceComponent::EndTurn(const ABFGameplayCueNotify_BossVoice& Cue)
{
	if (Turn == &Cue)
	{
		Turn = nullptr;
	}
}

TOptional<EBFBossVoice> UBFBossVoiceComponent::GetVoice() const
{
	return Turn.IsValid() ? Turn->Voice : TOptional<EBFBossVoice>();
}

const UBFBossVoiceSettings* UBFBossVoiceComponent::GetSettings() const
{
	const ABFBossCharacter* Boss = Cast<ABFBossCharacter>(GetOwner());
	const UBFBossCombatSettings* Combat = Boss ? Boss->GetCombat()->GetSettings() : nullptr;
	return Combat ? Combat->Voice.Get() : nullptr;
}

bool UBFBossVoiceComponent::HasFightBegun() const
{
	const ABFBossCharacter* Boss = Cast<ABFBossCharacter>(GetOwner());
	const UBFFightFlowSubsystem* Flow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>();
	return Boss && Flow && Flow->HasFightBegun(*Boss) && !Flow->IsLeavingFight();
}

void UBFBossVoiceComponent::SetIdleCue(const FGameplayTag& Cue)
{
	const FGameplayTag Before = IdleCue;
	if (Before == Cue)
	{
		return;
	}
	IdleCue = Cue;
	FGameplayCueParameters Parameters;
	Parameters.Instigator = GetOwner();
	Parameters.EffectCauser = GetOwner();
	Parameters.TargetAttachComponent = CastChecked<ABFBossCharacter>(GetOwner())->GetMesh();
	Parameters.Location = GetOwner()->GetActorLocation();
	if (Before.IsValid())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFBossVoice stop tag=%s frame=%llu time=%.4f"), *Before.ToString(), GFrameCounter, GetWorld()->GetTimeSeconds());
		UGameplayCueManager::RemoveGameplayCue_NonReplicated(GetOwner(), Before, Parameters);
	}
	if (Cue.IsValid())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFBossVoice start tag=%s frame=%llu time=%.4f"), *Cue.ToString(), GFrameCounter, GetWorld()->GetTimeSeconds());
		UGameplayCueManager::AddGameplayCue_NonReplicated(GetOwner(), Cue, Parameters);
	}
}
