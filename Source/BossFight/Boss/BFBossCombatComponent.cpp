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
#include "Boss/BFBossPatternSet.h"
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
	UE_LOG(LogBossFight, Log, TEXT("BFBossCombat begin seed=%d"), Seed);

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

TArray<FBFBossPatternRule> UBFBossCombatComponent::MakePatternRules(const UBFBossPatternSet& PatternSet, const AActor* Target) const
{
	TArray<FBFBossPatternRule> Rules;
	const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	for (const FBFBossPattern& Pattern : PatternSet.Patterns)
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

FBFBossPatternContext UBFBossCombatComponent::MakePatternContext(const UBFBossPatternSet& PatternSet, float Distance, float SignedYaw) const
{
	FBFBossPatternContext Context;
	Context.Distance = Distance;
	Context.SignedYaw = SignedYaw;
	Context.Now = GetWorld()->GetTimeSeconds();
	for (const FBFBossPattern& Pattern : PatternSet.Patterns)
	{
		const double* LastEnd = LastEndTimes.Find(Pattern.Attack.Get());
		Context.LastUsedTimes.Add(LastEnd ? *LastEnd : -UE_BIG_NUMBER);
	}
	return Context;
}

const FBFBossPattern* UBFBossCombatComponent::ChoosePattern(const UBFBossPatternSet& PatternSet, const AActor* Target, float Distance, float SignedYaw)
{
	if (!Target)
	{
		return nullptr;
	}
	const FBFBossPatternContext Context = MakePatternContext(PatternSet, Distance, SignedYaw);
	const FBFBossPatternChoice Choice = BFBossPatternRules::SelectPattern(MakePatternRules(PatternSet, Target), Context, Random);
	UE_LOG(LogBossFight, Log, TEXT("BFBossPattern choose seed=%d %s frame=%llu time=%.4f"), Seed, *Choice.Reason, GFrameCounter, Context.Now);
	return PatternSet.Patterns.IsValidIndex(Choice.Index) ? &PatternSet.Patterns[Choice.Index] : nullptr;
}

bool UBFBossCombatComponent::TryStartChosenAttack(const UBFBossPatternSet& PatternSet, AActor* Target)
{
	const UBFBossLocomotionComponent* Locomotion = GetLocomotion();
	if (IsDead() || !Target || !Locomotion)
	{
		return false;
	}
	const FBFBossPattern* Pattern = ChoosePattern(PatternSet, Target, Locomotion->GetDistanceTo(Target), Locomotion->GetSignedYawTo(Target));
	return Pattern && StartAttack(Target, Pattern->Attack);
}

bool UBFBossCombatComponent::StartPatternByName(const UBFBossPatternSet& PatternSet, FName PatternName, AActor* Target)
{
	const FBFBossPattern* Pattern = PatternSet.FindPattern(PatternName);
	if (!Pattern)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFBossCombat no pattern named %s in %s"), *PatternName.ToString(), *PatternSet.GetName());
		return false;
	}
	return StartAttack(Target, Pattern->Attack);
}

EBFBossStepResult UBFBossCombatComponent::StepApproach(float StopDistance)
{
	UBFBossLocomotionComponent* Locomotion = GetLocomotion();
	if (!Locomotion || IsDead())
	{
		return EBFBossStepResult::Failed;
	}
	const EBFBossMoveResult Result = Locomotion->MoveToward(GetTarget(), StopDistance);
	return Result == EBFBossMoveResult::Arrived || Result == EBFBossMoveResult::Turning ? EBFBossStepResult::Done : EBFBossStepResult::Running;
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
		InFlightAttack = Attack;
	}
	UE_LOG(LogBossFight, Log, TEXT("BFBossCombat start attack=%s started=%d frame=%llu time=%.4f"), *GetNameSafe(Attack), bStarted ? 1 : 0, GFrameCounter, GetWorld()->GetTimeSeconds());
	return bStarted;
}

void UBFBossCombatComponent::NotifyAttackEnded()
{
	// Cleared before the cancel below: the cancel ends the ability, whose end callback calls back in here.
	const UBFBossAttackDefinition* EndedAttack = InFlightAttack.Get();
	if (!EndedAttack)
	{
		return;
	}
	InFlightAttack.Reset();
	LastEndTimes.Add(EndedAttack, GetWorld()->GetTimeSeconds());
	UE_LOG(LogBossFight, Log, TEXT("BFBossCombat attack ended frame=%llu time=%.4f"), GFrameCounter, GetWorld()->GetTimeSeconds());
	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!ASC)
	{
		return;
	}
	// A boss that died mid-attack never recovers: the tree has left Engage, so nothing would clear the tag.
	if (!IsDead())
	{
		ASC->SetLooseGameplayTagCount(BFGameplayTags::State_Boss_Recovering, 1);
	}
	if (IsAttacking())
	{
		ASC->CancelAbility(UBFBossAttackAbility::StaticClass()->GetDefaultObject<UGameplayAbility>());
	}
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
	if (UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		ASC->SetLooseGameplayTagCount(BFGameplayTags::State_Boss_Recovering, 0);
	}
}

void UBFBossCombatComponent::OnAbilityEnded(const FAbilityEndedData& Data)
{
	if (Data.AbilityThatEnded && Data.AbilityThatEnded->IsA<UBFBossAttackAbility>())
	{
		NotifyAttackEnded();
	}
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
