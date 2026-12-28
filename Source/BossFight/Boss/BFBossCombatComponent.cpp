#include "Boss/BFBossCombatComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFBossAttackAbility.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"

void UBFBossCombatComponent::BeginPlay()
{
	Super::BeginPlay();

	UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (ASC && !ASC->FindAbilitySpecFromClass(UBFBossAttackAbility::StaticClass()))
	{
		ASC->GiveAbility(FGameplayAbilitySpec(UBFBossAttackAbility::StaticClass()));
	}
}

AActor* UBFBossCombatComponent::GetTarget() const
{
	return UGameplayStatics::GetPlayerPawn(this, 0);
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
	UE_LOG(LogBossFight, Log, TEXT("BFBossCombat start attack=%s started=%d frame=%llu time=%.4f"), *GetNameSafe(Attack), bStarted ? 1 : 0, GFrameCounter, GetWorld()->GetTimeSeconds());
	return bStarted;
}

bool UBFBossCombatComponent::IsAttacking() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	return ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_Attack);
}

const UBFBossAttackDefinition* UBFBossCombatComponent::GetCurrentAttack() const
{
	UAbilitySystemComponent* ASC = IsAttacking() ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()) : nullptr;
	const FGameplayAbilitySpec* Spec = ASC ? ASC->FindAbilitySpecFromClass(UBFBossAttackAbility::StaticClass()) : nullptr;
	const UBFBossAttackAbility* Ability = Spec ? Cast<UBFBossAttackAbility>(Spec->GetPrimaryInstance()) : nullptr;
	return Ability ? Ability->GetCurrentAttack() : nullptr;
}

bool UBFBossCombatComponent::IsDead() const
{
	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	return ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead);
}

bool UBFBossCombatComponent::IsTargetWatchable() const
{
	const ABFBossCharacter* Boss = Cast<ABFBossCharacter>(GetOwner());
	const UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetTarget());
	return Boss && TargetASC && !TargetASC->HasMatchingGameplayTag(BFGameplayTags::State_Dead)
		&& IsEngaged() && !Boss->IsInState(BFGameplayTags::State_Awaken) && !IsDead() && Boss->GetCharacterMovement()->IsMovingOnGround();
}

bool UBFBossCombatComponent::CanWatchTarget() const
{
	return IsTargetWatchable() && !IsAttacking() && !CastChecked<ABFBossCharacter>(GetOwner())->GetLocomotion()->IsOtherMontageActive();
}

bool UBFBossCombatComponent::CanWatchTargetInAttack() const
{
	return IsTargetWatchable() && IsAttacking();
}

bool UBFBossCombatComponent::IsEngaged() const
{
	const ABFBossCharacter* Boss = Cast<ABFBossCharacter>(GetOwner());
	const UStateTreeAIComponent* Tree = Boss ? Boss->GetStateTreeAI() : nullptr;
	if (!Tree)
	{
		return false;
	}
	return Tree->IsRunning() ? !Boss->IsInState(BFGameplayTags::State_Dormant) : bEngagedWithoutTree;
}
