#include "Character/BFTrainingDummy.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "BossFight.h"
#include "Combat/BFCollisionChannels.h"
#include "Combat/BFLockOnPointSet.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameplayEffectTypes.h"
#include "TimerManager.h"

ABFTrainingDummy::ABFTrainingDummy(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	CombatAttributes = CreateDefaultSubobject<UBFCombatAttributeSet>(TEXT("CombatAttributes"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetCapsuleComponent());
	Body->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	GetCapsuleComponent()->SetCollisionResponseToChannel(BFCollisionChannels::HitDetection, ECR_Overlap);

	AutoPossessAI = EAutoPossessAI::Disabled;
}

TConstArrayView<FBFLockOnPoint> ABFTrainingDummy::GetLockOnPoints() const
{
	return LockOnPoints ? TConstArrayView<FBFLockOnPoint>(LockOnPoints->Points) : TConstArrayView<FBFLockOnPoint>();
}

USceneComponent* ABFTrainingDummy::GetHitShakeComponent() const
{
	return Body;
}

void ABFTrainingDummy::BeginPlay()
{
	Super::BeginPlay();

	GetBFAbilitySystemComponent()->GetGameplayAttributeValueChangeDelegate(UBFCombatAttributeSet::GetHPAttribute()).AddUObject(this, &ThisClass::OnHPChanged);
}

void ABFTrainingDummy::OnHPChanged(const FOnAttributeChangeData& Data)
{
	UE_LOG(LogBossFight, Log, TEXT("BFDummy hp dummy=%s old=%.2f new=%.2f time=%.4f frame=%llu"), *GetName(), Data.OldValue, Data.NewValue, GetWorld()->GetTimeSeconds(), GFrameCounter);
	if (Data.NewValue > 0.f || GetWorldTimerManager().IsTimerActive(HPRefillTimer))
	{
		return;
	}
	GetWorldTimerManager().SetTimer(HPRefillTimer, this, &ThisClass::RefillHP, HPRefillDelaySeconds, false);
}

void ABFTrainingDummy::RefillHP()
{
	CombatAttributes->FillVitalsToMax();
	UE_LOG(LogBossFight, Log, TEXT("BFDummy refilled dummy=%s hp=%.2f time=%.4f frame=%llu"), *GetName(), CombatAttributes->GetHP(), GetWorld()->GetTimeSeconds(), GFrameCounter);
}
