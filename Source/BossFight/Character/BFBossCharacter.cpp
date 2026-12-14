#include "Character/BFBossCharacter.h"

#include "AbilitySystem/BFBossAttributeSet.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Boss/AI/BFBossAIController.h"
#include "Boss/BFBossBodyPushOutComponent.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "BossFight.h"
#include "Combat/BFCollisionChannels.h"
#include "Combat/BFHitSweepComponent.h"
#include "Combat/BFLockOnPointSet.h"
#include "Components/CapsuleComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "MotionWarpingComponent.h"
#include "StateTree.h"

ABFBossCharacter::ABFBossCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	CombatAttributes = CreateDefaultSubobject<UBFCombatAttributeSet>(TEXT("CombatAttributes"));
	BossAttributes = CreateDefaultSubobject<UBFBossAttributeSet>(TEXT("BossAttributes"));
	HitSweep = CreateDefaultSubobject<UBFHitSweepComponent>(TEXT("HitSweep"));
	Locomotion = CreateDefaultSubobject<UBFBossLocomotionComponent>(TEXT("Locomotion"));
	Combat = CreateDefaultSubobject<UBFBossCombatComponent>(TEXT("Combat"));
	BodyPushOut = CreateDefaultSubobject<UBFBossBodyPushOutComponent>(TEXT("BodyPushOut"));
	MotionWarping = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarping"));
	AIControllerClass = ABFBossAIController::StaticClass();

	// The player's weapon sweep traces HitDetection against the physics asset bodies.
	GetMesh()->SetCollisionResponseToChannel(BFCollisionChannels::HitDetection, ECR_Overlap);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// The physics asset bodies stop the player. The root capsule stands in the middle of the belly, so it lets the player through.
	GetMesh()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetMesh()->CanCharacterStepUpOn = ECB_No;
	GetMesh()->SetWalkableSlopeOverride(FWalkableSlopeOverride(WalkableSlope_Unwalkable, 0.f));
}

TConstArrayView<FBFLockOnPoint> ABFBossCharacter::GetLockOnPoints() const
{
	return LockOnPoints ? TConstArrayView<FBFLockOnPoint>(LockOnPoints->Points) : TConstArrayView<FBFLockOnPoint>();
}

void ABFBossCharacter::BeginPlay()
{
	Super::BeginPlay();

	UStateTreeAIComponent* StateTreeAI = GetStateTreeAI();
	if (AIStateTree && StateTreeAI && bStartAIOnBeginPlay)
	{
		StateTreeAI->StartLogic();
	}
}

UStateTreeAIComponent* ABFBossCharacter::GetStateTreeAI() const
{
	const ABFBossAIController* BossController = Cast<ABFBossAIController>(GetController());
	return BossController ? BossController->GetStateTreeAI() : nullptr;
}

void ABFBossCharacter::SendStateTreeEvent(const FGameplayTag& EventTag) const
{
	UStateTreeAIComponent* StateTreeAI = GetStateTreeAI();
	if (StateTreeAI && StateTreeAI->IsRunning())
	{
		StateTreeAI->SendStateTreeEvent(EventTag);
	}
}

void ABFBossCharacter::HandleDamaged(const FGameplayEffectContextHandle& Context, float Damage)
{
	Super::HandleDamaged(Context, Damage);
	SendStateTreeEvent(BFGameplayTags::Event_Damaged);
}

void ABFBossCharacter::HandleOutOfHP(const FGameplayEffectContextHandle& Context, float Damage)
{
	Super::HandleOutOfHP(Context, Damage);

	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	ASC->AddLooseGameplayTag(BFGameplayTags::State_Dead);
	// Cancel here so an attack in flight ends even without a StateTree (tests, cheats).
	ASC->CancelAllAbilities();
	// The tree goes to Dead on this event. A tree started later sees State.Dead and enters Dead too.
	SendStateTreeEvent(BFGameplayTags::Event_Death);
	Locomotion->StopMoving();
	UE_LOG(LogBossFight, Log, TEXT("BFBoss out of HP damage=%.2f frame=%llu"), Damage, GFrameCounter);
}
