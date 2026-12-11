#include "Boss/BFBossCombatComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossCombatSettings.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossLocomotionRules.h"
#include "Boss/BFBossLocomotionSettings.h"
#include "Boss/BFBossPatternRules.h"
#include "BossFight.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

UBFBossCombatComponent::UBFBossCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UBFBossCombatComponent::BeginPlay()
{
	Super::BeginPlay();

	Seed = Settings && Settings->RandomSeed != 0 ? Settings->RandomSeed : FMath::Rand();
	Random.Initialize(Seed);
	LastUsedTimes.Init(-UE_BIG_NUMBER, Settings ? Settings->Patterns.Num() : 0);
	UE_LOG(LogBossFight, Log, TEXT("BFBossCombat begin seed=%d patterns=%d"), Seed, LastUsedTimes.Num());

	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		if (!ASC->FindAbilitySpecFromClass(UBFBossAttackAbility::StaticClass()))
		{
			ASC->GiveAbility(FGameplayAbilitySpec(UBFBossAttackAbility::StaticClass()));
		}
		// Bookkeeping follows the ability, so an attack started without the StateTree still sets its cooldown and recovery.
		ASC->OnAbilityEnded.AddUObject(this, &ThisClass::OnAbilityEnded);
	}
}

AActor* UBFBossCombatComponent::GetTarget() const
{
	return UGameplayStatics::GetPlayerPawn(this, 0);
}

UBFBossLocomotionComponent* UBFBossCombatComponent::GetLocomotion() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UBFBossLocomotionComponent>() : nullptr;
}

TArray<FBFBossPatternRule> UBFBossCombatComponent::MakeRules(const AActor* Target) const
{
	TArray<FBFBossPatternRule> Rules;
	if (!Settings)
	{
		return Rules;
	}
	const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	for (const FBFBossPattern& Pattern : Settings->Patterns)
	{
		FBFBossPatternRule& Rule = Rules.AddDefaulted_GetRef();
		Rule.Name = Pattern.Name;
		Rule.MinDistance = Pattern.MinDistance;
		Rule.MaxDistance = Pattern.MaxDistance;
		Rule.MinAngle = Pattern.MinAngle;
		Rule.MaxAngle = Pattern.MaxAngle;
		Rule.Cooldown = Pattern.Cooldown;
		Rule.Weight = Pattern.Weight;
		for (const TPair<FGameplayTag, float>& Multiplier : Pattern.TargetTagWeightMultipliers)
		{
			if (TargetASC && TargetASC->HasMatchingGameplayTag(Multiplier.Key))
			{
				Rule.TargetTagMultiplier *= Multiplier.Value;
			}
		}
	}
	return Rules;
}

FBFBossPatternContext UBFBossCombatComponent::MakeContext(const AActor* Target) const
{
	FBFBossPatternContext Context;
	if (const UBFBossLocomotionComponent* Locomotion = GetLocomotion())
	{
		Context.Distance = Locomotion->GetDistanceTo(Target);
		Context.SignedYaw = Locomotion->GetSignedYawTo(Target);
	}
	Context.Now = GetWorld()->GetTimeSeconds();
	Context.LastUsedTimes = LastUsedTimes;
	return Context;
}

const UBFBossAttackDefinition* UBFBossCombatComponent::ChooseAttack(const AActor* Target)
{
	if (!Settings || !Target || !GetLocomotion())
	{
		return nullptr;
	}
	const FBFBossPatternContext Context = MakeContext(Target);
	const FBFBossPatternChoice Choice = BFBossPatternRules::SelectPattern(MakeRules(Target), Context, Random);
	UE_LOG(LogBossFight, Log, TEXT("BFBossPattern choose seed=%d %s frame=%llu time=%.4f"), Seed, *Choice.Reason, GFrameCounter, Context.Now);
	return Settings->Patterns.IsValidIndex(Choice.Index) ? Settings->Patterns[Choice.Index].Attack.Get() : nullptr;
}

bool UBFBossCombatComponent::StartAttack(const AActor* Target, const UBFBossAttackDefinition* Attack)
{
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	FGameplayAbilitySpec* Spec = ASC ? ASC->FindAbilitySpecFromClass(UBFBossAttackAbility::StaticClass()) : nullptr;
	if (!Spec || !Attack)
	{
		return false;
	}
	if (IsDead())
	{
		UE_LOG(LogBossFight, Log, TEXT("BFBossCombat start refused attack=%s reason=dead frame=%llu"), *GetNameSafe(Attack), GFrameCounter);
		return false;
	}
	FGameplayEventData Payload;
	Payload.Instigator = GetOwner();
	Payload.Target = Target;
	Payload.OptionalObject = Attack;
	const bool bStarted = ASC->TriggerAbilityFromGameplayEvent(Spec->Handle, ASC->AbilityActorInfo.Get(), FGameplayTag(), &Payload, *ASC);
	// A refused second request must not wipe the bookkeeping of the attack already in flight.
	if (bStarted)
	{
		InFlightPattern = Settings ? Settings->Patterns.IndexOfByPredicate([Attack](const FBFBossPattern& Pattern) { return Pattern.Attack == Attack; }) : INDEX_NONE;
	}
	UE_LOG(LogBossFight, Log, TEXT("BFBossCombat start attack=%s started=%d frame=%llu time=%.4f"), *GetNameSafe(Attack), bStarted ? 1 : 0, GFrameCounter, GetWorld()->GetTimeSeconds());
	return bStarted;
}

void UBFBossCombatComponent::NotifyAttackEnded()
{
	// Cleared before the cancel below: the cancel ends the ability, whose end callback calls back in here.
	const int32 EndedPattern = InFlightPattern;
	if (EndedPattern == INDEX_NONE)
	{
		return;
	}
	InFlightPattern = INDEX_NONE;
	if (LastUsedTimes.IsValidIndex(EndedPattern))
	{
		LastUsedTimes[EndedPattern] = GetWorld()->GetTimeSeconds();
	}
	bNeedsRecovery = true;
	UE_LOG(LogBossFight, Log, TEXT("BFBossCombat attack ended frame=%llu time=%.4f"), GFrameCounter, GetWorld()->GetTimeSeconds());
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()); ASC && IsAttacking())
	{
		ASC->CancelAbility(UBFBossAttackAbility::StaticClass()->GetDefaultObject<UGameplayAbility>());
	}
}

EBFBossStepResult UBFBossCombatComponent::StepApproach()
{
	UBFBossLocomotionComponent* Locomotion = GetLocomotion();
	if (!Locomotion || IsDead())
	{
		return EBFBossStepResult::Failed;
	}
	if (HasEligiblePattern())
	{
		return EBFBossStepResult::Done;
	}
	const EBFBossMoveResult Result = Locomotion->MoveToward(GetTarget(), GetApproachStopDistance());
	return Result == EBFBossMoveResult::Arrived || Result == EBFBossMoveResult::Turning ? EBFBossStepResult::Done : EBFBossStepResult::Running;
}

EBFBossStepResult UBFBossCombatComponent::StepTurn()
{
	UBFBossLocomotionComponent* Locomotion = GetLocomotion();
	if (!Locomotion || IsDead())
	{
		return EBFBossStepResult::Failed;
	}
	return Locomotion->TurnToward(GetTarget()) == EBFBossMoveResult::Arrived ? EBFBossStepResult::Done : EBFBossStepResult::Running;
}

float UBFBossCombatComponent::BeginRecovery()
{
	const float Seconds = Settings ? BFBossPatternRules::RollRecoverSeconds(Settings->RecoverMinSeconds, Settings->RecoverMaxSeconds, Random) : 0.f;
	UE_LOG(LogBossFight, Log, TEXT("BFBossCombat recover seconds=%.2f frame=%llu time=%.4f"), Seconds, GFrameCounter, GetWorld()->GetTimeSeconds());
	return Seconds;
}

void UBFBossCombatComponent::FinishRecovery()
{
	bNeedsRecovery = false;
}

bool UBFBossCombatComponent::HasEligiblePattern() const
{
	const AActor* Target = GetTarget();
	// A dead boss answers no to every StateTree question, so a restarted tree falls through to Wait instead of failing Attack each tick.
	return !IsDead() && Settings && Target && GetLocomotion() && BFBossPatternRules::HasEligiblePattern(MakeRules(Target), MakeContext(Target));
}

bool UBFBossCombatComponent::NeedsTurn() const
{
	const UBFBossLocomotionComponent* Locomotion = GetLocomotion();
	const AActor* Target = GetTarget();
	return !IsDead() && Locomotion && Target && Locomotion->GetSettings()
		&& BFBossLocomotionRules::ShouldTurn(Locomotion->GetSignedYawTo(Target), Locomotion->GetSettings()->TurnStartAngle);
}

bool UBFBossCombatComponent::NeedsApproach() const
{
	const UBFBossLocomotionComponent* Locomotion = GetLocomotion();
	const AActor* Target = GetTarget();
	return !IsDead() && Locomotion && Target && Settings && Locomotion->GetDistanceTo(Target) > Settings->ApproachStartDistance;
}

float UBFBossCombatComponent::GetApproachStopDistance() const
{
	return Settings ? Settings->ApproachStopDistance + Settings->ApproachStopTravel : 0.f;
}

void UBFBossCombatComponent::OnAbilityEnded(const FAbilityEndedData& Data)
{
	if (Data.AbilityThatEnded && Data.AbilityThatEnded->IsA<UBFBossAttackAbility>())
	{
		NotifyAttackEnded();
	}
}

bool UBFBossCombatComponent::StartPatternByName(FName PatternName, AActor* Target)
{
	const FBFBossPattern* Pattern = Settings ? Settings->Patterns.FindByPredicate([PatternName](const FBFBossPattern& Candidate) { return Candidate.Name == PatternName; }) : nullptr;
	if (!Pattern)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFBossCombat no pattern named %s"), *PatternName.ToString());
		return false;
	}
	return StartAttack(Target, Pattern->Attack);
}

bool UBFBossCombatComponent::TryStartChosenAttack(AActor* Target)
{
	// Dead bosses do not roll, so the pattern stream stays where it was.
	return !IsDead() && StartAttack(Target, ChooseAttack(Target));
}

bool UBFBossCombatComponent::IsAttacking() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	return ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack);
}

bool UBFBossCombatComponent::IsDead() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	return ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead);
}
