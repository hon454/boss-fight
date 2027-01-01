#include "BFCheatSubsystem.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Algo/AllOf.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "BFTuningNames.h"
#include "BFTuningValues.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossLocomotionSettings.h"
#include "BossFightTuning.h"
#include "Character/BFBossCharacter.h"
#include "Character/BFPlayerCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Player/BFIntroSubsystem.h"

const TCHAR* const UBFCheatSubsystem::WaiveStaminaCost = TEXT("bf.Cheat.WaiveStaminaCost");
const TCHAR* const UBFCheatSubsystem::StepTurn = TEXT("bf.LockOn.StepTurn");
const TArray<const TCHAR*> UBFCheatSubsystem::HitOverlays = { TEXT("bf.Overlay.Sweeps"), TEXT("bf.Overlay.EnemySweeps"), TEXT("bf.Overlay.BossProjectiles") };

namespace
{
	// Attacks aimed further round than this are for a player beside or behind the boss.
	constexpr float FrontAimDegrees = 60.f;

	void SetVariable(const TCHAR* Name, const TCHAR* Value)
	{
		if (IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			Variable->Set(Value, ECVF_SetByConsole);
		}
	}

	template <typename T>
	T* FindAttributes(const UAbilitySystemComponent* ASC)
	{
		T* Found = nullptr;
		if (ASC)
		{
			for (UAttributeSet* Set : ASC->GetSpawnedAttributes())
			{
				Found = Found ? Found : Cast<T>(Set);
			}
		}
		return Found;
	}
}

bool UBFCheatSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UBFCheatSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UBFCheatSubsystem, STATGROUP_Tickables);
}

void UBFCheatSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	TArray<const TCHAR*> Names = HitOverlays;
	Names.Add(WaiveStaminaCost);
	Names.Add(StepTurn);
	for (const TCHAR* Name : Names)
	{
		if (const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			VariablesAtStart.Add(Name, Variable->GetString());
		}
	}
}

void UBFCheatSubsystem::Deinitialize()
{
	// Console variables outlive the world.
	for (const TPair<FString, FString>& Variable : VariablesAtStart)
	{
		const IConsoleVariable* Now = IConsoleManager::Get().FindConsoleVariable(*Variable.Key);
		if (Now && Now->GetString() != Variable.Value)
		{
			SetVariable(*Variable.Key, *Variable.Value);
		}
	}
	Super::Deinitialize();
}

void UBFCheatSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	ApplyToCharacters();
	UpdateBossTree();
	UpdateRepeat();
}

ABFPlayerCharacter* UBFCheatSubsystem::FindPlayer() const
{
	if (ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(UGameplayStatics::GetPlayerPawn(GetWorld(), 0)))
	{
		return Player;
	}
	for (TActorIterator<ABFPlayerCharacter> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

ABFBossCharacter* UBFCheatSubsystem::FindBoss() const
{
	for (TActorIterator<ABFBossCharacter> It(GetWorld()); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

UAbilitySystemComponent* UBFCheatSubsystem::FindPlayerASC() const
{
	return BFTuningValues::FindAbilitySystem(FindPlayer());
}

UAbilitySystemComponent* UBFCheatSubsystem::FindBossASC() const
{
	return BFTuningValues::FindAbilitySystem(FindBoss());
}

bool UBFCheatSubsystem::SetPlayerHP(float HP)
{
	UAbilitySystemComponent* ASC = FindPlayerASC();
	return ASC && BFTuningValues::SetHP(*ASC, HP);
}

bool UBFCheatSubsystem::SetPlayerStamina(float Stamina)
{
	UAbilitySystemComponent* ASC = FindPlayerASC();
	return ASC && BFTuningValues::SetStamina(*ASC, Stamina);
}

bool UBFCheatSubsystem::FillPlayer()
{
	ABFPlayerCharacter* Player = FindPlayer();
	const UAbilitySystemComponent* ASC = FindPlayerASC();
	if (!ASC || BFTuningValues::IsDead(*ASC))
	{
		return false;
	}
	Player->FillAllVitalsToMax();
	return true;
}

bool UBFCheatSubsystem::KillPlayer()
{
	UAbilitySystemComponent* ASC = FindPlayerASC();
	if (ASC)
	{
		BFTuningValues::Kill(*ASC);
		UE_LOG(LogBFTuning, Log, TEXT("BFCheat kill player hp=%.2f"), ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()));
	}
	return ASC != nullptr;
}

void UBFCheatSubsystem::SetInvulnerability(EBFInvulnerability NewInvulnerability)
{
	Invulnerability = NewInvulnerability;
	ApplyToCharacters();
}

void UBFCheatSubsystem::SetStaminaUnlimited(bool bUnlimited)
{
	const FString* AtStart = VariablesAtStart.Find(WaiveStaminaCost);
	// A value above 0 at the start was a cheat too.
	const bool bRestore = AtStart && FCString::Atoi(**AtStart) <= 0;
	SetVariable(WaiveStaminaCost, bUnlimited ? TEXT("1") : bRestore ? **AtStart : TEXT("-1"));
}

bool UBFCheatSubsystem::IsStaminaUnlimited() const
{
	const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(WaiveStaminaCost);
	return Variable && Variable->GetInt() > 0;
}

void UBFCheatSubsystem::SetFlaskUnlimited(bool bUnlimited)
{
	bFlaskUnlimited = bUnlimited;
	ApplyToCharacters();
}

bool UBFCheatSubsystem::SetBossHP(float HP)
{
	UAbilitySystemComponent* ASC = FindBossASC();
	return ASC && BFTuningValues::SetHP(*ASC, HP);
}

bool UBFCheatSubsystem::FillBoss()
{
	ABFBossCharacter* Boss = FindBoss();
	const UAbilitySystemComponent* ASC = FindBossASC();
	if (!ASC || BFTuningValues::IsDead(*ASC))
	{
		return false;
	}
	Boss->FillAllVitalsToMax();
	return true;
}

bool UBFCheatSubsystem::KillBoss()
{
	UAbilitySystemComponent* ASC = FindBossASC();
	if (ASC)
	{
		BFTuningValues::Kill(*ASC);
		UE_LOG(LogBFTuning, Log, TEXT("BFCheat kill boss hp=%.2f"), ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()));
	}
	return ASC != nullptr;
}

void UBFCheatSubsystem::SetBossUndying(bool bUndying)
{
	bBossUndying = bUndying;
	ApplyToCharacters();
}

bool UBFCheatSubsystem::SetBossHeldStill(bool bHeldStill)
{
	ABFBossCharacter* Boss = FindBoss();
	UStateTreeAIComponent* Tree = Boss ? Boss->GetStateTreeAI() : nullptr;
	if (!Tree)
	{
		return false;
	}
	bBossHeldStill = bHeldStill;
	if (!bHeldStill && !Tree->IsRunning() && !bTreeStoppedByCheat && !RepeatedAttack)
	{
		// A boss placed with its tree off, not one that a cheat stopped.
		Tree->StartLogic();
	}
	UpdateBossTree();
	UE_LOG(LogBFTuning, Log, TEXT("BFCheat boss held=%d tree_running=%d"), bHeldStill ? 1 : 0, Tree->IsRunning() ? 1 : 0);
	return true;
}

void UBFCheatSubsystem::SetGameSpeed(float Speed)
{
	GameSpeed = FMath::Clamp(Speed, 0.05f, 4.f);
	UGameplayStatics::SetGlobalTimeDilation(this, GameSpeed);
}

void UBFCheatSubsystem::SetHitsShown(bool bShown)
{
	for (const TCHAR* Overlay : HitOverlays)
	{
		SetVariable(Overlay, bShown ? TEXT("1") : TEXT("0"));
	}
}

bool UBFCheatSubsystem::AreHitsShown() const
{
	return Algo::AllOf(HitOverlays, [](const TCHAR* Overlay)
	{
		const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(Overlay);
		return Variable && Variable->GetBool();
	});
}

void UBFCheatSubsystem::SetStepTurnOn(bool bOn)
{
	SetVariable(StepTurn, bOn ? TEXT("1") : TEXT("0"));
}

bool UBFCheatSubsystem::IsStepTurnOn() const
{
	const IConsoleVariable* Variable = IConsoleManager::Get().FindConsoleVariable(StepTurn);
	return Variable && Variable->GetBool();
}

bool UBFCheatSubsystem::SkipIntro()
{
	UBFIntroSubsystem* Intro = GetWorld()->GetSubsystem<UBFIntroSubsystem>();
	if (Intro)
	{
		UE_LOG(LogBFTuning, Log, TEXT("BFCheat skip intro had_intro=%d"), Intro->GetPhase() != EBFIntroPhase::Done ? 1 : 0);
		Intro->EndForGood();
	}
	return Intro != nullptr;
}

void UBFCheatSubsystem::RepeatAttack(const UBFBossAttackDefinition* Attack)
{
	RepeatedAttack = Attack;
	bRepeatedAttackRan = false;
	NextRepeatTime = 0.f;
	UE_LOG(LogBFTuning, Log, TEXT("BFCheat repeat attack=%s"), *GetNameSafe(Attack));
	UpdateBossTree();
}

bool UBFCheatSubsystem::BackToStart()
{
	UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>();
	if (FightFlow)
	{
		FightFlow->StartRetry();
	}
	return FightFlow != nullptr;
}

TArray<FString> UBFCheatSubsystem::GetActiveNames() const
{
	TArray<FString> Names;
	const auto Add = [&Names](bool bActive, const FString& Name)
	{
		if (bActive)
		{
			Names.Add(Name);
		}
	};
	Add(Invulnerability == EBFInvulnerability::NoDamage, TEXT("무적: 피해 없음"));
	Add(Invulnerability == EBFInvulnerability::NoHit, TEXT("무적: 맞지 않음"));
	Add(IsStaminaUnlimited(), TEXT("Stamina 무한"));
	Add(bFlaskUnlimited, TEXT("Flask 무한"));
	Add(bBossUndying, TEXT("드래곤 안 죽음"));
	Add(bBossHeldStill, TEXT("드래곤 가만히 있기"));
	Add(RepeatedAttack != nullptr, GetRepeatName());
	Add(!FMath::IsNearlyEqual(GameSpeed, 1.f), FString::Printf(TEXT("게임 속도 %g배"), GameSpeed));
	Add(AreHitsShown(), TEXT("공격 판정 보기"));
	return Names;
}

FString UBFCheatSubsystem::GetRepeatName() const
{
	return RepeatedAttack ? TEXT("공격 반복: ") + BFTuningNames::GetAttackName(RepeatedAttack->GetName()) : FString();
}

void UBFCheatSubsystem::ApplyToCharacters()
{
	UAbilitySystemComponent* PlayerASC = FindPlayerASC();
	if (UBFCombatAttributeSet* Attributes = FindAttributes<UBFCombatAttributeSet>(PlayerASC))
	{
		Attributes->SetHPProtection(Invulnerability == EBFInvulnerability::NoDamage ? EBFHPProtection::KeepHP : EBFHPProtection::None);
	}
	if (UBFPlayerAttributeSet* Attributes = FindAttributes<UBFPlayerAttributeSet>(PlayerASC))
	{
		Attributes->SetFlaskChargesKept(bFlaskUnlimited);
	}
	UAbilitySystemComponent* Untouchable = Invulnerability == EBFInvulnerability::NoHit ? PlayerASC : nullptr;
	if (UntouchableASC.Get() != Untouchable)
	{
		// A count of its own, next to the one the dodge adds and takes away.
		if (UAbilitySystemComponent* Old = UntouchableASC.Get())
		{
			Old->RemoveLooseGameplayTag(BFGameplayTags::State_IFrames);
		}
		if (Untouchable)
		{
			Untouchable->AddLooseGameplayTag(BFGameplayTags::State_IFrames);
		}
		UntouchableASC = Untouchable;
	}
	if (UBFCombatAttributeSet* Attributes = FindAttributes<UBFCombatAttributeSet>(FindBossASC()))
	{
		Attributes->SetHPProtection(bBossUndying ? EBFHPProtection::KeepAboveZero : EBFHPProtection::None);
	}
}

void UBFCheatSubsystem::UpdateBossTree()
{
	ABFBossCharacter* Boss = FindBoss();
	const UStateTreeAIComponent* Tree = Boss ? Boss->GetStateTreeAI() : nullptr;
	if (!Tree)
	{
		return;
	}
	// The death is a state of the tree.
	const bool bWantsStopped = (bBossHeldStill || RepeatedAttack) && !Boss->GetCombat()->IsDead();
	if (bWantsStopped && Tree->IsRunning())
	{
		StopBossTree(*Boss);
	}
	else if (!bWantsStopped && bTreeStoppedByCheat)
	{
		StartBossTree(*Boss);
	}
	if (bSkipsAwakening)
	{
		const UAnimInstance* AnimInstance = Boss->GetMesh()->GetAnimInstance();
		const UAnimMontage* Montage = Boss->IsInState(BFGameplayTags::State_Awaken) && AnimInstance ? AnimInstance->GetCurrentActiveMontage() : nullptr;
		if (Montage)
		{
			Boss->PlayAwakenFrom(FMath::Max(Montage->GetPlayLength() - Montage->GetDefaultBlendOutTime() - 0.05f, 0.f), 1.f);
		}
		bSkipsAwakening = !Montage && Tree->IsRunning();
	}
}

void UBFCheatSubsystem::StopBossTree(ABFBossCharacter& Boss)
{
	// The HP bar goes by the tree.
	Boss.GetCombat()->SetEngagedWithoutTree(Boss.GetCombat()->IsEngaged() || RepeatedAttack != nullptr);
	Boss.GetStateTreeAI()->StopLogic(TEXT("Cheat"));
	Boss.GetLocomotion()->StopMoving();
	bTreeStoppedByCheat = true;
	bSkipsAwakening = false;
}

void UBFCheatSubsystem::StartBossTree(ABFBossCharacter& Boss)
{
	const bool bWasEngaged = Boss.GetCombat()->IsEngaged();
	Boss.GetCombat()->SetEngagedWithoutTree(false);
	bTreeStoppedByCheat = false;
	Boss.GetStateTreeAI()->StartLogic();
	// The tree starts asleep. A dragon that was fighting goes on with the fight instead of waking up for 12 seconds.
	if (bWasEngaged && !Boss.GetCombat()->IsDead())
	{
		Boss.RequestAwaken();
		bSkipsAwakening = true;
	}
}

void UBFCheatSubsystem::UpdateRepeat()
{
	const ABFBossCharacter* Boss = RepeatedAttack ? FindBoss() : nullptr;
	UBFBossCombatComponent* Combat = Boss ? Boss->GetCombat() : nullptr;
	const AActor* Target = Combat ? Combat->GetTarget() : nullptr;
	const UAbilitySystemComponent* TargetASC = BFTuningValues::FindAbilitySystem(Target);
	if (!TargetASC || BFTuningValues::IsDead(*TargetASC) || Combat->IsDead())
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (Combat->IsAttacking())
	{
		bRepeatedAttackRan = true;
		return;
	}
	if (bRepeatedAttackRan)
	{
		bRepeatedAttackRan = false;
		NextRepeatTime = Now + (Combat->GetSettings() ? Combat->GetSettings()->RecoverSeconds : 0.f);
	}
	if (Now < NextRepeatTime)
	{
		return;
	}
	const FVector ToTarget = (Target->GetActorLocation() - Boss->GetActorLocation()).GetSafeNormal2D();
	const float OffAim = FMath::Abs(FMath::FindDeltaAngleDegrees(Boss->GetActorRotation().Yaw, ToTarget.Rotation().Yaw));
	UBFBossLocomotionComponent* Locomotion = Boss->GetLocomotion();
	const bool bAimsAhead = FMath::Abs(RepeatedAttack->AimYawDegrees) <= FrontAimDegrees;
	const bool bTurns = Locomotion->IsTurning() || (bAimsAhead && Locomotion->GetSettings() && OffAim >= Locomotion->GetSettings()->TurnStartAngle);
	if (!bTurns || Locomotion->TurnToward(Target) != EBFBossMoveResult::Turning)
	{
		Combat->StartAttack(Target, RepeatedAttack);
	}
}
