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
#include "Combat/BFDamageApplication.h"
#include "Combat/BFHitDetectionRules.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameplayEffect.h"
#include "Tests/BFTestAttackRules.h"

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
	float InRadius, float InFirstFireDelaySeconds, float InIntervalSeconds, float InDebugDrawSeconds)
{
	AttackDefinition = const_cast<UBFAttackDefinition*>(InAttackDefinition);
	DamageEffect = InDamageEffect.Get();
	AttackPower = InAttackPower;
	SweepStart = InSweepStart;
	SweepEnd = InSweepEnd;
	Radius = InRadius;
	FirstFireDelaySeconds = InFirstFireDelaySeconds;
	IntervalSeconds = InIntervalSeconds;
	DebugDrawSeconds = InDebugDrawSeconds;
	SecondsUntilFire = FirstFireDelaySeconds;
	if (HasActorBegunPlay())
	{
		AbilitySystemComponent->SetNumericAttributeBase(UBFCombatAttributeSet::GetAttackPowerAttribute(), AttackPower);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFTestHitSweep configured actor=%s attack=%s effect=%s attack_power=%.2f start=%s end=%s radius=%.1f first=%.3f interval=%.3f"), *GetName(),
		*GetNameSafe(AttackDefinition), *GetNameSafe(DamageEffect), AttackPower, *SweepStart.ToCompactString(), *SweepEnd.ToCompactString(), Radius, FirstFireDelaySeconds, IntervalSeconds);
}

void ABFTestHitSweepActor::Follow(AActor* InTarget, EBFHitDirection InDirection, bool bInRotateDirection)
{
	FollowTarget = InTarget;
	FollowDirection = InDirection;
	bRotateDirection = bInRotateDirection;
	PlaceAroundFollowTarget();
	UE_LOG(LogBossFight, Log, TEXT("BFTestHitSweep follow actor=%s target=%s direction=%s rotate=%d"), *GetName(), *GetNameSafe(InTarget), *UEnum::GetValueAsString(FollowDirection),
		bRotateDirection ? 1 : 0);
}

void ABFTestHitSweepActor::PlaceAroundFollowTarget()
{
	const AActor* Target = FollowTarget.Get();
	if (!Target)
	{
		return;
	}
	const FRotator Yaw(0.f, Target->GetActorRotation().Yaw, 0.f);
	const FVector ChestOffset = Yaw.UnrotateVector(GetChestPoint(*Target) - Target->GetActorLocation());
	const BFTestAttackRules::FBFTestAttackPlacement Placement = BFTestAttackRules::MakePlacement(FollowDirection, BFTestAttackRules::AttackerDistance, ChestOffset);
	SetActorLocationAndRotation(Target->GetActorLocation() + Yaw.RotateVector(Placement.AttackerOffset), Yaw);
	SweepStart = Placement.SweepStart;
	SweepEnd = Placement.SweepEnd;
}

FVector ABFTestHitSweepActor::GetChestPoint(const AActor& Target)
{
	const ACharacter* Character = Cast<ACharacter>(&Target);
	const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	if (Mesh && Mesh->GetBoneIndex(BFTestAttackRules::ChestBoneName) != INDEX_NONE)
	{
		return Mesh->GetBoneLocation(BFTestAttackRules::ChestBoneName);
	}
	return Target.GetActorLocation() + FVector(0.f, 0.f, BFTestAttackRules::ChestHeight);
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

	PlaceAroundFollowTarget();
	if (IntervalSeconds <= 0.f)
	{
		return;
	}
	SecondsUntilFire -= DeltaSeconds;
	if (SecondsUntilFire <= 0.f)
	{
		SecondsUntilFire += IntervalSeconds;
		FireSweep();
		if (FollowTarget.IsValid() && bRotateDirection)
		{
			FollowDirection = BFTestAttackRules::GetNextDirection(FollowDirection);
			PlaceAroundFollowTarget();
		}
	}
}

int32 ABFTestHitSweepActor::FireSweep()
{
	++FireCount;
	const FVector Start = GetActorTransform().TransformPosition(SweepStart);
	const FVector End = GetActorTransform().TransformPosition(SweepEnd);
	const FCollisionShape Sphere = FCollisionShape::MakeSphere(Radius);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BFTestHitSweep), false, this);

	TArray<FHitResult> Hits;
	GetWorld()->SweepMultiByChannel(Hits, Start, End, FQuat::Identity, BFCollisionChannels::HitDetection, Sphere, Params);
	const TArray<FHitResult> NewHits = BFHitDetectionRules::SelectNewHits(Hits, TSet<TObjectKey<AActor>>(), this);

	UE_LOG(LogBossFight, Log, TEXT("BFTestHitSweep fire actor=%s count=%d start=%s end=%s radius=%.1f direction=%s hits=%d time=%.4f frame=%llu"), *GetName(), FireCount,
		*Start.ToCompactString(), *End.ToCompactString(), Radius, FollowTarget.IsValid() ? *UEnum::GetValueAsString(FollowDirection) : TEXT("none"), NewHits.Num(), GetWorld()->GetTimeSeconds(), GFrameCounter);
	if (DebugDrawSeconds > 0.f)
	{
		const FColor Color = NewHits.IsEmpty() ? FColor::Red : FColor::Green;
		DrawDebugSphere(GetWorld(), Start, Radius, 16, Color, false, DebugDrawSeconds);
		if (!Start.Equals(End))
		{
			DrawDebugSphere(GetWorld(), End, Radius, 16, Color, false, DebugDrawSeconds);
			DrawDebugLine(GetWorld(), Start, End, Color, false, DebugDrawSeconds);
		}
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
	const EBFAttackHitResult Result = ApplyDamage(*TargetASC, Hit);
	bLastHitNegated = Result == EBFAttackHitResult::Negated;
	bLastHitGuarded = Result == EBFAttackHitResult::Guarded;
	UE_LOG(LogBossFight, Log, TEXT("BFTestHitSweep hit event target=%s bone=%s negated=%d guarded=%d frame=%llu"), *GetNameSafe(LastHitTarget.Get()), *LastHitBoneName.ToString(),
		bLastHitNegated ? 1 : 0, bLastHitGuarded ? 1 : 0, GFrameCounter);
	if (!bLastHitNegated)
	{
		ExecuteHitStop(*TargetASC);
	}
}

EBFAttackHitResult ABFTestHitSweepActor::ApplyDamage(UAbilitySystemComponent& TargetASC, const FHitResult* Hit) const
{
	if (!DamageEffect || !AttackDefinition)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFTestHitSweep damage skipped effect=%s attack=%s"), *GetNameSafe(DamageEffect), *GetNameSafe(AttackDefinition));
		return EBFAttackHitResult::Negated;
	}
	return BFDamageApplication::ApplyAttackDamage(*AbilitySystemComponent, TargetASC, TSubclassOf<UGameplayEffect>(DamageEffect.Get()), *AttackDefinition, 1.f, Hit);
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
