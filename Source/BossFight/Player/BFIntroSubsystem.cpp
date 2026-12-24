#include "Player/BFIntroSubsystem.h"

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossIntroSettings.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "BossFight.h"
#include "Camera/BFIntroCameraPlayer.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Combat/BFLockOnComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameplayCueManager.h"
#include "LevelSequence.h"
#include "Player/BFPlayerController.h"

namespace BFIntroData
{
	// States of ST_Dragon (build_dragon_statetree.py).
	const FName DormantState(TEXT("Dormant"));
	const FName AwakenState(TEXT("Awaken"));

	const TCHAR* ToString(EBFIntroPhase Phase)
	{
		switch (Phase)
		{
		case EBFIntroPhase::Waiting: return TEXT("Waiting");
		case EBFIntroPhase::FadingOut: return TEXT("FadingOut");
		case EBFIntroPhase::Playing: return TEXT("Playing");
		case EBFIntroPhase::Ending: return TEXT("Ending");
		case EBFIntroPhase::Black: return TEXT("Black");
		case EBFIntroPhase::FadingIn: return TEXT("FadingIn");
		default: return TEXT("Done");
		}
	}
}

const TCHAR* const UBFIntroSubsystem::WakeMark = TEXT("Wake");
const TCHAR* const UBFIntroSubsystem::EyeCutMark = TEXT("EyeCut");
const TCHAR* const UBFIntroSubsystem::EyesOpenMark = TEXT("EyesOpen");
const TCHAR* const UBFIntroSubsystem::FullSpeedMark = TEXT("FullSpeed");

bool UBFIntroSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UBFIntroSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBFIntroSubsystem, STATGROUP_Tickables);
}

bool UBFIntroSubsystem::IsTickable() const
{
	return Phase != EBFIntroPhase::Done;
}

// This runs before any actor begins play, so the boss's tree starts with the tag on.
void UBFIntroSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	TActorIterator<ABFBossCharacter> It(&InWorld);
	if (It && InWorld.GetFirstLocalPlayerFromController())
	{
		Arm(**It);
	}
}

void UBFIntroSubsystem::OnWorldEndPlay(UWorld& InWorld)
{
	if (Camera)
	{
		Camera->Stop();
	}
	Phase = EBFIntroPhase::Done;
	Super::OnWorldEndPlay(InWorld);
}

bool UBFIntroSubsystem::Arm(ABFBossCharacter& InBoss)
{
	const UBFBossCombatSettings* CombatSettings = InBoss.GetCombat()->GetSettings();
	const UBFBossIntroSettings* IntroSettings = CombatSettings ? CombatSettings->Intro.Get() : nullptr;
	const FBFBossIntroTake* Take = IntroSettings ? IntroSettings->GetActiveTake() : nullptr;
	if (Phase != EBFIntroPhase::Done || !Take || !Take->Sequence)
	{
		return false;
	}
	Boss = &InBoss;
	Settings = IntroSettings;
	Camera = NewObject<UBFIntroCameraPlayer>(this);
	StartKind = EBFIntroStart::None;
	Darkness = 0.f;
	bBossDamaged = false;
	bSleepTimed = false;
	bWakeAsked = false;
	bAwakenTimed = false;
	bAtFullSpeed = false;
	bAwakenSkipped = false;
	bResumed = false;
	SetBossTag(BFGameplayTags::State_IntroPending, true);
	SetPhase(EBFIntroPhase::Waiting);
	return true;
}

void UBFIntroSubsystem::HandleBossDamaged(const ABFBossCharacter& InBoss)
{
	if (Phase == EBFIntroPhase::Waiting && Boss == &InBoss)
	{
		bBossDamaged = true;
	}
}

bool UBFIntroSubsystem::TrySkip()
{
	if (!BFIntroRules::CanSkip(Phase))
	{
		return false;
	}
	UE_LOG(LogBossFight, Log, TEXT("BFIntro skipped in=%s take_seconds=%.3f"), BFIntroData::ToString(Phase), Camera->GetSeconds());
	SetPhase(EBFIntroPhase::Ending);
	return true;
}

void UBFIntroSubsystem::EndForGood()
{
	if (Phase != EBFIntroPhase::Done)
	{
		GiveBackView();
		Finish();
	}
}

void UBFIntroSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Boss.IsValid())
	{
		EndForGood();
		return;
	}
	PhaseSeconds += DeltaTime;
	const float FadeSeconds = Settings->FadeSeconds;
	Darkness = BFIntroRules::AdvanceDarkness(Darkness, Phase, DeltaTime, FadeSeconds);
	switch (Phase)
	{
	case EBFIntroPhase::Waiting:
		UpdateWaiting();
		break;
	case EBFIntroPhase::FadingOut:
		if (Darkness >= 1.f)
		{
			PlayTake();
		}
		break;
	case EBFIntroPhase::Playing:
		FollowTake(DeltaTime);
		if (BFIntroRules::ShouldEnd(Camera->GetSeconds(), UBFIntroCameraPlayer::GetLengthSeconds(*Settings->GetActiveTake()->Sequence), FadeSeconds))
		{
			SetPhase(EBFIntroPhase::Ending);
		}
		break;
	case EBFIntroPhase::Ending:
		FollowTake(DeltaTime);
		if (Darkness >= 1.f)
		{
			EnterBlack();
		}
		break;
	case EBFIntroPhase::Black:
	{
		SettleBoss();
		const bool bReady = bResumed && Boss->IsInState(BFIntroData::AwakenState);
		if (BFIntroRules::ShouldReveal(PhaseSeconds, Settings->BlackSeconds, Settings->MaxBlackSeconds, bReady))
		{
			if (!bReady)
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFIntro shows the fight before %s is ready for it"), *Boss->GetName());
			}
			Reveal();
		}
		break;
	}
	case EBFIntroPhase::FadingIn:
		if (Darkness <= 0.f)
		{
			Finish();
		}
		break;
	default:
		break;
	}
	if (APlayerController* PlayerController = GetPlayerController(); PlayerController && IsRunning())
	{
		UBFIntroCameraPlayer::SetDarkness(*PlayerController, Darkness);
	}
}

void UBFIntroSubsystem::UpdateWaiting()
{
	const ABFPlayerCharacter* Player = GetPlayer();
	if (!Player)
	{
		return;
	}
	FBFIntroStartQuery Query;
	Query.bBossDead = IsBossDead();
	Query.bBossDormant = Boss->IsInState(BFIntroData::DormantState);
	Query.bPlayerDead = IsPlayerDead();
	Query.bBossDamaged = bBossDamaged;
	Query.Distance = Boss->GetLocomotion()->GetDistanceTo(Player);
	Query.AwakenDistance = Boss->GetCombat()->GetSettings()->AwakenDistance;
	switch (const EBFIntroStart Decision = BFIntroRules::DecideStart(Query))
	{
	case EBFIntroStart::FromSleep:
	case EBFIntroStart::FromWake:
		Start(Decision);
		break;
	case EBFIntroStart::WakeOnly:
		WakeBossWithoutIntro();
		break;
	case EBFIntroStart::Cancel:
		Finish();
		break;
	default:
		break;
	}
}

void UBFIntroSubsystem::Start(EBFIntroStart NewStart)
{
	StartKind = NewStart;
	StartTime = GetWorld()->GetTimeSeconds();
	HoldPlayer(true);
	SetPhase(EBFIntroPhase::FadingOut);
}

// The screen is black. The deaths are read again: a blow may have landed after the start.
void UBFIntroSubsystem::PlayTake()
{
	if (IsBossDead())
	{
		EndForGood();
		return;
	}
	const FBFBossIntroTake& Take = *Settings->GetActiveTake();
	const TOptional<float> Wake = UBFIntroCameraPlayer::FindMarkSeconds(*Take.Sequence, WakeMark);
	WakeSeconds = Wake.Get(0.f);
	EyeCutSeconds = UBFIntroCameraPlayer::FindMarkSeconds(*Take.Sequence, EyeCutMark);
	EyesOpenSeconds = UBFIntroCameraPlayer::FindMarkSeconds(*Take.Sequence, EyesOpenMark);
	FullSpeedSeconds = UBFIntroCameraPlayer::FindMarkSeconds(*Take.Sequence, FullSpeedMark).Get(TNumericLimits<float>::Max());
	const float FromSeconds = StartKind == EBFIntroStart::FromWake ? EyeCutSeconds.Get(WakeSeconds) : 0.f;
	if (IsPlayerDead() || !Wake.IsSet() || !Camera->Play(*GetWorld(), *Take.Sequence, *Boss, FromSeconds))
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFIntro cannot play take=%s wake_mark=%d player_dead=%d"), *Take.Name.ToString(), Wake.IsSet() ? 1 : 0, IsPlayerDead() ? 1 : 0);
		WakeBossWithoutIntro();
		return;
	}
	if (ABFPlayerCharacter* Player = HeldPlayer.Get(); Player && Settings->bHidePlayer)
	{
		Player->SetActorHiddenInGame(true);
	}
	NumCuesPlayed = 0;
	while (Take.Cues.IsValidIndex(NumCuesPlayed) && Take.Cues[NumCuesPlayed].Seconds < FromSeconds)
	{
		++NumCuesPlayed;
	}
	SetPhase(EBFIntroPhase::Playing);
	FollowTake(0.f);
}

// The sequence moves its cameras before the actors tick, and this runs after them. So the boss is told one frame early: the cut and the
// boss's change meet on one frame.
void UBFIntroSubsystem::FollowTake(float DeltaTime)
{
	if (!Camera->IsActive())
	{
		return;
	}
	const float NextSeconds = Camera->GetSeconds() + DeltaTime;
	const FBFBossIntroTake& Take = *Settings->GetActiveTake();
	MoveEyes(NextSeconds);
	PlayCues();
	// The awakening begins on the sleep's last pose. The breathing of the sleep is placed so that it gets there as the boss wakes.
	if (!bSleepTimed && !bWakeAsked && EyeCutSeconds.IsSet() && NextSeconds >= EyeCutSeconds.GetValue())
	{
		bSleepTimed = Boss->PlaySleepToEndIn(WakeSeconds - Camera->GetSeconds());
	}
	if (!bWakeAsked && NextSeconds >= WakeSeconds)
	{
		bWakeAsked = true;
		Boss->RequestAwaken();
		UE_LOG(LogBossFight, Log, TEXT("BFIntro wakes the boss take_seconds=%.3f mark=%.3f"), Camera->GetSeconds(), WakeSeconds);
	}
	// The montage begins a tick after the boss is asked, so its time and speed are set then.
	const float SlowSeconds = FullSpeedSeconds - WakeSeconds;
	if (bWakeAsked && !bAwakenTimed)
	{
		bAwakenTimed = Boss->PlayAwakenFrom(BFIntroRules::AwakenSeconds(Camera->GetSeconds() - WakeSeconds, SlowSeconds, Take.AwakenPlayRate), Take.AwakenPlayRate);
	}
	if (bAwakenTimed && !bAtFullSpeed && NextSeconds >= FullSpeedSeconds)
	{
		const float MontageSeconds = BFIntroRules::AwakenSeconds(NextSeconds - WakeSeconds, SlowSeconds, Take.AwakenPlayRate) - DeltaTime;
		bAtFullSpeed = Boss->PlayAwakenFrom(MontageSeconds, 1.f);
		UE_LOG(LogBossFight, Log, TEXT("BFIntro awakening at full speed from=%.3f take_seconds=%.3f"), MontageSeconds, Camera->GetSeconds());
	}
	if (bWakeAsked && !bAwakenSkipped && Take.SkipsInAwaken() && NextSeconds >= WakeSeconds + Take.AwakenSkipFromSeconds)
	{
		bAwakenSkipped = true;
		const bool bJumped = Boss->PlayAwakenFrom(Take.AwakenSkipToSeconds, 1.f);
		UE_LOG(LogBossFight, Log, TEXT("BFIntro awakening jumps to=%.3f done=%d take_seconds=%.3f"), Take.AwakenSkipToSeconds, bJumped ? 1 : 0, Camera->GetSeconds());
	}
}

void UBFIntroSubsystem::MoveEyes(float TakeSeconds) const
{
	if (EyesOpenSeconds.IsSet())
	{
		const float SinceOpening = TakeSeconds - EyesOpenSeconds.GetValue();
		Boss->SetEyes(BFIntroRules::EyesOpenAlpha(SinceOpening, Settings->EyesOpenSeconds),
			BFIntroRules::EyeLook(Settings->GetActiveTake()->EyeLooks, SinceOpening, Settings->EyeDartSeconds));
	}
}

void UBFIntroSubsystem::PlayCues()
{
	const TArray<FBFIntroCue>& Cues = Settings->GetActiveTake()->Cues;
	for (; Cues.IsValidIndex(NumCuesPlayed) && Camera->GetSeconds() >= Cues[NumCuesPlayed].Seconds; ++NumCuesPlayed)
	{
		const FBFIntroCue& Cue = Cues[NumCuesPlayed];
		FGameplayCueParameters Parameters;
		FVector Location = Boss->GetMesh()->GetSocketTransform(Cue.Bone).TransformPosition(Cue.Offset);
		if (Cue.bOnFloor)
		{
			Location.Z = Boss->GetActorLocation().Z - Boss->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		}
		Parameters.Location = Location;
		UGameplayCueManager::AddGameplayCue_NonReplicated(Boss.Get(), Cue.Cue, Parameters);
		UE_LOG(LogBossFight, Log, TEXT("BFIntro cue %s on take_seconds=%.3f at=%s"), *Cue.Cue.ToString(), Camera->GetSeconds(), *Location.ToCompactString());
	}
}

void UBFIntroSubsystem::EndCues()
{
	const FBFBossIntroTake* Take = Settings->GetActiveTake();
	for (; Boss.IsValid() && Take && NumCuesPlayed > 0; --NumCuesPlayed)
	{
		UGameplayCueManager::RemoveGameplayCue_NonReplicated(Boss.Get(), Take->Cues[NumCuesPlayed - 1].Cue, FGameplayCueParameters());
	}
}

void UBFIntroSubsystem::EnterBlack()
{
	SetPhase(EBFIntroPhase::Black);
	LetGoOfBoss();
	SettleBoss();
	GiveBackView();
}

// However far the take came, the fight lights up on the same frame of the awakening. A boss that still sleeps wakes first.
void UBFIntroSubsystem::SettleBoss()
{
	if (bResumed)
	{
		return;
	}
	if (Boss->IsInState(BFIntroData::DormantState))
	{
		Boss->RequestAwaken();
	}
	else if (Boss->IsInState(BFIntroData::AwakenState))
	{
		const float MontageSeconds = BFIntroRules::ResumeAwakenFrom(Settings->ResumeAwakenAtSeconds, PhaseSeconds, Settings->BlackSeconds);
		bResumed = Boss->PlayAwakenFrom(MontageSeconds, 1.f);
		UE_LOG(LogBossFight, Log, TEXT("BFIntro awakening resumes from=%.3f done=%d black_seconds=%.3f"), MontageSeconds, bResumed ? 1 : 0, PhaseSeconds);
	}
}

// The eyes go back to the clip, and an awakening that the take had slowed goes on from where it is at its own speed.
void UBFIntroSubsystem::LetGoOfBoss()
{
	if (ABFBossCharacter* HeldBoss = Boss.Get())
	{
		HeldBoss->SetEyes(0.f, FRotator::ZeroRotator);
		HeldBoss->SetAwakenPlayRate(1.f);
	}
}

void UBFIntroSubsystem::Reveal()
{
	SetBossTag(BFGameplayTags::State_IntroPending, false);
	HoldPlayer(false);
	SetPhase(EBFIntroPhase::FadingIn);
}

// The game camera, the player's body and the lock-on's hold on the camera. The end gives them back while the screen is black.
void UBFIntroSubsystem::GiveBackView()
{
	Camera->Stop();
	EndCues();
	if (ABFPlayerCharacter* Player = HeldPlayer.Get())
	{
		Player->SetActorHiddenInGame(false);
		Player->GetLockOn()->SetYawHeld(false);
	}
}

void UBFIntroSubsystem::Finish()
{
	SetBossTag(BFGameplayTags::State_IntroPending, false);
	LetGoOfBoss();
	HoldPlayer(false);
	Darkness = 0.f;
	if (APlayerController* PlayerController = GetPlayerController(); PlayerController && IsRunning())
	{
		UBFIntroCameraPlayer::SetDarkness(*PlayerController, Darkness);
	}
	SetPhase(EBFIntroPhase::Done);
}

void UBFIntroSubsystem::WakeBossWithoutIntro()
{
	EndForGood();
	Boss->RequestAwaken();
}

void UBFIntroSubsystem::HoldPlayer(bool bHold)
{
	if (bHold == HeldPlayer.IsValid())
	{
		return;
	}
	ABFPlayerCharacter* Player = bHold ? GetPlayer() : HeldPlayer.Get();
	HeldPlayer = bHold ? Player : nullptr;
	if (!Player)
	{
		return;
	}
	if (bHold)
	{
		Player->GetLockOn()->SetYawHeld(true);
	}
	if (ABFPlayerController* PlayerController = Cast<ABFPlayerController>(Player->GetController()))
	{
		PlayerController->SetPawnInputHeld(EBFInputHoldReason::Intro, bHold);
	}
}

void UBFIntroSubsystem::SetPhase(EBFIntroPhase NewPhase)
{
	const double Now = GetWorld()->GetTimeSeconds();
	UE_LOG(LogBossFight, Log, TEXT("BFIntro phase %s -> %s boss=%s start=%d since_start=%.3f take_seconds=%.3f time=%.4f frame=%llu"), BFIntroData::ToString(Phase), BFIntroData::ToString(NewPhase),
		*GetNameSafe(Boss.Get()), static_cast<int32>(StartKind), StartKind == EBFIntroStart::None ? 0.0 : Now - StartTime, Camera->GetSeconds(), Now, GFrameCounter);
	Phase = NewPhase;
	PhaseSeconds = 0.f;
}

void UBFIntroSubsystem::SetBossTag(const FGameplayTag& Tag, bool bOn) const
{
	if (const ABFBossCharacter* TaggedBoss = Boss.Get())
	{
		TaggedBoss->GetAbilitySystemComponent()->SetLooseGameplayTagCount(Tag, bOn ? 1 : 0);
	}
}

bool UBFIntroSubsystem::IsBossDead() const
{
	return Boss->GetCombat()->IsDead();
}

bool UBFIntroSubsystem::IsPlayerDead() const
{
	const ABFPlayerCharacter* Player = GetPlayer();
	return !Player || Player->GetAbilitySystemComponent()->HasMatchingGameplayTag(BFGameplayTags::State_Dead);
}

ABFPlayerCharacter* UBFIntroSubsystem::GetPlayer() const
{
	const APlayerController* PlayerController = GetPlayerController();
	return PlayerController ? Cast<ABFPlayerCharacter>(PlayerController->GetPawn()) : nullptr;
}

APlayerController* UBFIntroSubsystem::GetPlayerController() const
{
	return GetWorld()->GetFirstPlayerController();
}
