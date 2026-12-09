#include "Tests/BFTestHitSweepActor.h"

#if WITH_EDITOR

#include "Abilities/GameplayAbilityTargetTypes.h"
#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemGlobals.h"
#include "BossFight.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFCollisionChannels.h"
#include "Combat/BFDamageRules.h"
#include "Combat/BFHitDetectionRules.h"
#include "Components/SceneComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameplayEffect.h"

ABFTestHitSweepActor::ABFTestHitSweepActor()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	AbilitySystemComponent = CreateDefaultSubobject<UBFAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	CombatAttributes = CreateDefaultSubobject<UBFCombatAttributeSet>(TEXT("CombatAttributes"));
}

void ABFTestHitSweepActor::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
	ABFTestHitSweepActor* This = CastChecked<ABFTestHitSweepActor>(InThis);
	Collector.AddReferencedObject(This->AttackDefinition);
	Collector.AddReferencedObject(This->DamageEffect);
	Collector.AddReferencedObject(This->AbilitySystemComponent);
	Collector.AddReferencedObject(This->CombatAttributes);
	Super::AddReferencedObjects(InThis, Collector);
}

UAbilitySystemComponent* ABFTestHitSweepActor::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ABFTestHitSweepActor::Configure(const UBFAttackDefinition* InAttackDefinition, TSubclassOf<UGameplayEffect> InDamageEffect, float InAttackPower, FVector InSweepStart, FVector InSweepEnd,
	float InRadius, float InHalfHeight, float InFirstFireDelaySeconds, float InIntervalSeconds, float InDebugDrawSeconds)
{
	AttackDefinition = const_cast<UBFAttackDefinition*>(InAttackDefinition);
	DamageEffect = InDamageEffect.Get();
	AttackPower = InAttackPower;
	SweepStart = InSweepStart;
	SweepEnd = InSweepEnd;
	Radius = InRadius;
	HalfHeight = InHalfHeight;
	FirstFireDelaySeconds = InFirstFireDelaySeconds;
	IntervalSeconds = InIntervalSeconds;
	DebugDrawSeconds = InDebugDrawSeconds;
	SecondsUntilFire = FirstFireDelaySeconds;
	if (HasActorBegunPlay())
	{
		AbilitySystemComponent->SetNumericAttributeBase(UBFCombatAttributeSet::GetAttackPowerAttribute(), AttackPower);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFTestHitSweep configured actor=%s attack=%s effect=%s attack_power=%.2f start=%s end=%s radius=%.1f half_height=%.1f first=%.3f interval=%.3f"), *GetName(),
		*GetNameSafe(AttackDefinition), *GetNameSafe(DamageEffect), AttackPower, *SweepStart.ToCompactString(), *SweepEnd.ToCompactString(), Radius, HalfHeight, FirstFireDelaySeconds, IntervalSeconds);
}

void ABFTestHitSweepActor::BeginPlay()
{
	Super::BeginPlay();

	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	AbilitySystemComponent->SetNumericAttributeBase(UBFCombatAttributeSet::GetAttackPowerAttribute(), AttackPower);
	HitEventHandle = AbilitySystemComponent->GenericGameplayEventCallbacks.FindOrAdd(BFGameplayTags::Event_Hit).AddUObject(this, &ThisClass::OnHitEvent);
	SecondsUntilFire = FirstFireDelaySeconds;
}

void ABFTestHitSweepActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (FGameplayEventMulticastDelegate* Delegate = AbilitySystemComponent->GenericGameplayEventCallbacks.Find(BFGameplayTags::Event_Hit))
	{
		Delegate->Remove(HitEventHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void ABFTestHitSweepActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IntervalSeconds <= 0.f)
	{
		return;
	}
	SecondsUntilFire -= DeltaSeconds;
	if (SecondsUntilFire <= 0.f)
	{
		SecondsUntilFire += IntervalSeconds;
		FireSweep();
	}
}

int32 ABFTestHitSweepActor::FireSweep()
{
	++FireCount;
	const FVector Start = GetActorTransform().TransformPosition(SweepStart);
	const FVector End = GetActorTransform().TransformPosition(SweepEnd);
	const FCollisionShape Capsule = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BFTestHitSweep), false, this);

	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, BFCollisionChannels::HitDetection, Capsule, Params);
	const TArray<FHitResult> NewHits = BFHitDetectionRules::SelectNewHits(Hits, TSet<TObjectKey<AActor>>(), this);

	UE_LOG(LogBossFight, Log, TEXT("BFTestHitSweep fire actor=%s count=%d start=%s end=%s radius=%.1f half_height=%.1f hits=%d time=%.4f frame=%llu"), *GetName(), FireCount,
		*Start.ToCompactString(), *End.ToCompactString(), Radius, HalfHeight, NewHits.Num(), GetWorld()->GetTimeSeconds(), GFrameCounter);
	if (DebugDrawSeconds > 0.f)
	{
		const FColor Color = NewHits.IsEmpty() ? FColor::Red : FColor::Green;
		DrawDebugCapsule(GetWorld(), Start, HalfHeight, Radius, FQuat::Identity, Color, false, DebugDrawSeconds);
		DrawDebugCapsule(GetWorld(), End, HalfHeight, Radius, FQuat::Identity, Color, false, DebugDrawSeconds);
		DrawDebugLine(GetWorld(), Start, End, Color, false, DebugDrawSeconds);
	}

	for (const FHitResult& Hit : NewHits)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFTestHitSweep hit actor=%s component=%s bone=%s point=%s frame=%llu"), *GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()),
			*Hit.BoneName.ToString(), *Hit.ImpactPoint.ToCompactString(), GFrameCounter);
		FGameplayEventData Payload;
		Payload.EventTag = BFGameplayTags::Event_Hit;
		Payload.Instigator = this;
		Payload.Target = Hit.GetActor();
		Payload.TargetData.Add(new FGameplayAbilityTargetData_SingleTargetHit(Hit));
		UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(this, BFGameplayTags::Event_Hit, Payload);
	}
	return NewHits.Num();
}

void ABFTestHitSweepActor::OnHitEvent(const FGameplayEventData* Payload)
{
	if (!Payload)
	{
		return;
	}
	++HitEventCount;
	const FHitResult* Hit = Payload->TargetData.Num() > 0 && Payload->TargetData.Get(0) ? Payload->TargetData.Get(0)->GetHitResult() : nullptr;
	LastHitTarget = const_cast<AActor*>(Payload->Target.Get());
	LastHitBoneName = Hit ? Hit->BoneName : NAME_None;

	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Payload->Target.Get());
	if (!TargetASC)
	{
		return;
	}
	bLastHitNegated = BFDamageRules::IsDamageNegatedByState(TargetASC->GetOwnedGameplayTags());
	UE_LOG(LogBossFight, Log, TEXT("BFTestHitSweep hit event target=%s bone=%s negated=%d frame=%llu"), *GetNameSafe(LastHitTarget.Get()), *LastHitBoneName.ToString(), bLastHitNegated ? 1 : 0, GFrameCounter);
	ApplyDamage(*TargetASC, Hit);
	if (!bLastHitNegated)
	{
		ExecuteHitStop(*TargetASC);
	}
}

void ABFTestHitSweepActor::ApplyDamage(UAbilitySystemComponent& TargetASC, const FHitResult* Hit) const
{
	if (!DamageEffect || !AttackDefinition)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFTestHitSweep damage skipped effect=%s attack=%s"), *GetNameSafe(DamageEffect), *GetNameSafe(AttackDefinition));
		return;
	}
	FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
	Context.AddSourceObject(AttackDefinition);
	if (Hit)
	{
		Context.AddHitResult(*Hit, true);
	}
	const FGameplayEffectSpecHandle Spec = AbilitySystemComponent->MakeOutgoingSpec(TSubclassOf<UGameplayEffect>(DamageEffect.Get()), 1.f, Context);
	if (!Spec.IsValid())
	{
		return;
	}
	Spec.Data->SetSetByCallerMagnitude(BFGameplayTags::SetByCaller_AttackMultiplier, AttackDefinition->AttackMultiplier);
	AbilitySystemComponent->ApplyGameplayEffectSpecToTarget(*Spec.Data, &TargetASC);
}

void ABFTestHitSweepActor::ExecuteHitStop(UAbilitySystemComponent& TargetASC) const
{
	FGameplayCueParameters Parameters;
	Parameters.SourceObject = AttackDefinition;
	Parameters.Instigator = const_cast<ABFTestHitSweepActor*>(this);
	Parameters.EffectCauser = const_cast<ABFTestHitSweepActor*>(this);
	TargetASC.ExecuteGameplayCue(BFGameplayTags::GameplayCue_HitStop, Parameters);
}

#endif
