#include "Boss/BFBossProjectileComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossProjectileDefinition.h"
#include "Boss/BFBossProjectileRules.h"
#include "BossFight.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFCollisionChannels.h"
#include "Combat/BFDamageApplication.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "FXSystemComponent.h"
#include "GameFramework/Character.h"
#include "GameplayCueManager.h"

const FName UBFBossProjectileComponent::FlightFadeParameter(TEXT("User.FlightFade"));

UBFBossProjectileComponent::UBFBossProjectileComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = true;
}

void UBFBossProjectileComponent::LaunchOnce(const UBFBossProjectileDefinition* Definition, USkeletalMeshComponent* Mesh)
{
	if (Definition && Mesh)
	{
		Launch(*Definition, *Mesh);
	}
}

void UBFBossProjectileComponent::BeginEmitting(const UBFBossProjectileDefinition* Definition, USkeletalMeshComponent* Mesh)
{
	if (!Definition || !Mesh)
	{
		return;
	}
	FEmitter& Emitter = Emitters.AddDefaulted_GetRef();
	Emitter.Definition = Definition;
	Emitter.Mesh = Mesh;
	UE_LOG(LogBossFight, Log, TEXT("BFBossProjectile emit begin definition=%s interval=%.3f frame=%llu time=%.4f"), *GetNameSafe(Definition), Definition->EmitInterval, GFrameCounter,
		GetWorld()->GetTimeSeconds());
	for (int32 Count = BFBossProjectileRules::CountEmissions(-1.f, 0.f, Definition->EmitInterval); Count > 0; --Count)
	{
		Launch(*Definition, *Mesh);
	}
}

void UBFBossProjectileComponent::EndEmitting(const UBFBossProjectileDefinition* Definition)
{
	const int32 Removed = Emitters.RemoveAll([Definition](const FEmitter& Emitter) { return Emitter.Definition.Get() == Definition; });
	if (Removed > 0)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFBossProjectile emit end definition=%s frame=%llu time=%.4f"), *GetNameSafe(Definition), GFrameCounter, GetWorld()->GetTimeSeconds());
	}
}

void UBFBossProjectileComponent::StopEmitting()
{
	Emitters.Reset();
}

void UBFBossProjectileComponent::ClearAll()
{
	const int32 Count = Projectiles.Num();
	for (FProjectile& Projectile : Projectiles)
	{
		const UBFBossProjectileDefinition* Definition = Projectile.Definition.Get();
		if (Definition && !Projectile.bExploding)
		{
			EndFlightCue(Projectile, *Definition);
		}
		if (USceneComponent* Anchor = Projectile.CueAnchor.Get())
		{
			CueAnchors.Remove(Anchor);
			Anchor->DestroyComponent();
		}
	}
	Projectiles.Reset();
	Emitters.Reset();
	LastHitTimes.Reset();
	RecentSweeps.Reset();
	UE_LOG(LogBossFight, Log, TEXT("BFBossProjectile clear projectiles=%d frame=%llu time=%.4f"), Count, GFrameCounter, GetWorld()->GetTimeSeconds());
}

void UBFBossProjectileComponent::ResetHitHistory()
{
	LastHitTimes.Reset();
}

void UBFBossProjectileComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const double OldestKept = GetWorld()->GetTimeSeconds() - RecentSweepSeconds;
	RecentSweeps.RemoveAll([OldestKept](const FBFBossProjectileSweepRecord& Record) { return Record.Time < OldestKept; });
	for (FEmitter& Emitter : Emitters)
	{
		const UBFBossProjectileDefinition* Definition = Emitter.Definition.Get();
		USkeletalMeshComponent* Mesh = Emitter.Mesh.Get();
		const float Previous = Emitter.Age;
		Emitter.Age += DeltaTime;
		if (!Definition || !Mesh)
		{
			continue;
		}
		for (int32 Count = BFBossProjectileRules::CountEmissions(Previous, Emitter.Age, Definition->EmitInterval); Count > 0; --Count)
		{
			Launch(*Definition, *Mesh);
		}
	}
	for (int32 Index = Projectiles.Num() - 1; Index >= 0; --Index)
	{
		if (!Advance(Projectiles[Index], DeltaTime))
		{
			if (USceneComponent* Anchor = Projectiles[Index].CueAnchor.Get())
			{
				CueAnchors.Remove(Anchor);
				Anchor->DestroyComponent();
			}
			Projectiles.RemoveAt(Index);
		}
	}
}

void UBFBossProjectileComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Emitters.Reset();
	Projectiles.Reset();
	CueAnchors.Reset();
	Super::EndPlay(EndPlayReason);
}

FVector UBFBossProjectileComponent::FindTargetAimPoint(const UBFBossProjectileDefinition& Definition) const
{
	const UBFBossCombatComponent* Combat = GetOwner() ? GetOwner()->FindComponentByClass<UBFBossCombatComponent>() : nullptr;
	const AActor* Target = Combat ? Combat->GetTarget() : nullptr;
	return Target ? Target->GetActorLocation() + Definition.TargetOffset : FVector::ZeroVector;
}

FVector UBFBossProjectileComponent::FindLandingPoint() const
{
	const UBFBossCombatComponent* Combat = GetOwner() ? GetOwner()->FindComponentByClass<UBFBossCombatComponent>() : nullptr;
	const AActor* Target = Combat ? Combat->GetTarget() : nullptr;
	if (!Target)
	{
		return GetOwner()->GetActorLocation();
	}
	const ACharacter* Character = Cast<ACharacter>(Target);
	const float HalfHeight = Character && Character->GetCapsuleComponent() ? Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 0.f;
	return Target->GetActorLocation() - FVector(0.f, 0.f, HalfHeight);
}

void UBFBossProjectileComponent::Launch(const UBFBossProjectileDefinition& Definition, USkeletalMeshComponent& Mesh)
{
	const FTransform Bone = Mesh.GetSocketTransform(Definition.SpawnBone);
	const FVector Origin = Bone.TransformPosition(Definition.SpawnOffset);
	FVector Gap = FVector::ZeroVector;
	FVector Upper = FVector::ZeroVector;
	const bool bFromMouth = Definition.Mouth.IsSet() && BFBossMouth::Directions(Mesh, Definition.Mouth, Gap, Upper);
	const FVector Forward = BFBossProjectileRules::LevelDirection(bFromMouth ? Gap : Bone.TransformVectorNoScale(Definition.SpawnDirection), Definition.bLevelDirection);
	const FVector AimPoint = Definition.bAimAtTarget ? FindTargetAimPoint(Definition) : FVector::ZeroVector;
	const FVector Direction = Definition.bAimAtTarget && !AimPoint.IsZero()
		? BFBossProjectileRules::AimDirection(Forward, AimPoint - Origin, Definition.MaxAimAngleDegrees)
		: Forward;
	const bool bLob = Definition.Path == EBFBossProjectilePath::Lob;
	const FVector Landing = bLob ? FindLandingPoint() : FVector::ZeroVector;
	const int32 FanCount = bLob ? 1 : FMath::Max(Definition.FanCount, 1);
	UE_LOG(LogBossFight, Log, TEXT("BFBossProjectile launch definition=%s id=%d fan=%d path=%s origin=%s direction=%s landing=%s frame=%llu time=%.4f"), *GetNameSafe(&Definition), NextId + 1,
		FanCount, bLob ? TEXT("lob") : TEXT("straight"), *Origin.ToCompactString(), *Direction.ToCompactString(), *Landing.ToCompactString(), GFrameCounter, GetWorld()->GetTimeSeconds());
	const FVector FanSide = BFBossProjectileRules::LevelDirection(Bone.TransformVectorNoScale(Definition.FanSide), Definition.bLevelDirection);
	for (int32 Index = 0; Index < FanCount; ++Index)
	{
		LaunchSphere(Definition, Origin, BFBossProjectileRules::FanDirection(Direction, FanSide, Definition.FanDegrees, Index, FanCount), Landing);
	}
	if (Definition.LaunchCue.IsValid())
	{
		FGameplayCueParameters Parameters;
		Parameters.Location = Origin;
		Parameters.Normal = Direction;
		Parameters.SourceObject = &Definition;
		Parameters.Instigator = GetOwner();
		Parameters.EffectCauser = GetOwner();
		Parameters.TargetAttachComponent = &Mesh;
		UGameplayCueManager::ExecuteGameplayCue_NonReplicated(GetOwner(), Definition.LaunchCue, Parameters);
	}
}

void UBFBossProjectileComponent::LaunchSphere(const UBFBossProjectileDefinition& Definition, const FVector& Origin, const FVector& Direction, const FVector& Landing)
{
	FProjectile& Projectile = Projectiles.AddDefaulted_GetRef();
	Projectile.Definition = &Definition;
	Projectile.Id = ++NextId;
	Projectile.Origin = Origin;
	Projectile.Direction = Direction;
	Projectile.Landing = Landing;
	if (Definition.FlightCue.IsValid())
	{
		USceneComponent* Anchor = NewObject<USceneComponent>(GetOwner());
		Anchor->SetUsingAbsoluteLocation(true);
		Anchor->SetUsingAbsoluteRotation(true);
		Anchor->SetWorldLocation(Projectile.Origin);
		Anchor->RegisterComponent();
		CueAnchors.Add(Anchor);
		Projectile.CueAnchor = Anchor;
		FGameplayCueParameters Parameters;
		Parameters.Location = Projectile.Origin;
		Parameters.SourceObject = &Definition;
		Parameters.Instigator = GetOwner();
		Parameters.EffectCauser = GetOwner();
		Parameters.TargetAttachComponent = Anchor;
		UGameplayCueManager::AddGameplayCue_NonReplicated(GetOwner(), Definition.FlightCue, Parameters);
	}
}

bool UBFBossProjectileComponent::Advance(FProjectile& Projectile, float DeltaTime)
{
	const UBFBossProjectileDefinition* Definition = Projectile.Definition.Get();
	if (!Definition)
	{
		return false;
	}
	if (Projectile.bExploding)
	{
		Projectile.ExplosionAge += DeltaTime;
		SweepSphere(*Definition, Projectile.Id, Projectile.Landing, Projectile.Landing, Definition->ExplosionRadius);
		return Projectile.ExplosionAge < Definition->ExplosionSeconds;
	}
	if (Projectile.bFading)
	{
		USceneComponent* Anchor = Projectile.CueAnchor.Get();
		if (!Anchor)
		{
			return false;
		}
		const FVector From = BFBossProjectileRules::StraightPosition(Projectile.Origin, Projectile.Direction, Definition->Speed, Projectile.Age);
		Projectile.Age += DeltaTime;
		MoveCueAnchor(Projectile, From, BFBossProjectileRules::StraightPosition(Projectile.Origin, Projectile.Direction, Definition->Speed, Projectile.Age));
		const float Fade = (Projectile.Age - Definition->Range / Definition->Speed) / Definition->FlightFadeSeconds;
		for (USceneComponent* Child : Anchor->GetAttachChildren())
		{
			if (UFXSystemComponent* Effect = Cast<UFXSystemComponent>(Child))
			{
				Effect->SetFloatParameter(FlightFadeParameter, FMath::Min(Fade, 1.f));
			}
		}
		if (Fade < 1.f)
		{
			return true;
		}
		EndFlightCue(Projectile, *Definition);
		return false;
	}

	if (Definition->Path == EBFBossProjectilePath::Straight)
	{
		const FVector From = BFBossProjectileRules::StraightPosition(Projectile.Origin, Projectile.Direction, Definition->Speed, Projectile.Age);
		Projectile.Age += DeltaTime;
		const float Age = BFBossProjectileRules::IsStraightSpent(Definition->Speed, Definition->Range, Projectile.Age) && Definition->Speed > 0.f ? Definition->Range / Definition->Speed : Projectile.Age;
		FVector To = BFBossProjectileRules::StraightPosition(Projectile.Origin, Projectile.Direction, Definition->Speed, Age);
		const float Radius = BFBossProjectileRules::StraightRadius(Definition->StartRadius, Definition->EndRadius, Definition->Range, Definition->Speed * Age);
		FVector WorldImpact = To;
		const bool bHitWorld = Definition->bExplodeOnImpact && FindWorldImpact(From, To, Radius, WorldImpact);
		if (bHitWorld)
		{
			To = WorldImpact;
		}
		FVector TargetImpact = To;
		const bool bHitTarget = SweepSphere(*Definition, Projectile.Id, From, To, Radius, &TargetImpact) && Definition->bExplodeOnImpact;
		if (bHitTarget)
		{
			To = TargetImpact;
		}
		MoveCueAnchor(Projectile, From, To);
		if (bHitWorld || bHitTarget)
		{
			Projectile.Landing = To;
			Explode(Projectile, *Definition);
			return true;
		}
		if (BFBossProjectileRules::IsStraightSpent(Definition->Speed, Definition->Range, Projectile.Age))
		{
			Projectile.bFading = Definition->Speed > 0.f && Definition->FlightFadeSeconds > 0.f && Projectile.CueAnchor.IsValid();
			// Where the sphere is now. The last step above is cut at Range, so the next one must not make up for it.
			Projectile.Age = Age;
			if (!Projectile.bFading)
			{
				EndFlightCue(Projectile, *Definition);
			}
			return Projectile.bFading;
		}
		return true;
	}
	const FVector From = BFBossProjectileRules::LobPosition(Projectile.Origin, Projectile.Landing, Definition->ArcHeight, Projectile.Age / Definition->FlightSeconds);
	Projectile.Age += DeltaTime;
	const FVector To = BFBossProjectileRules::LobPosition(Projectile.Origin, Projectile.Landing, Definition->ArcHeight, Projectile.Age / Definition->FlightSeconds);
	if (Definition->FlightRadius > 0.f)
	{
		SweepSphere(*Definition, Projectile.Id, From, To, Definition->FlightRadius);
	}
	MoveCueAnchor(Projectile, From, To);
	if (Projectile.Age >= Definition->FlightSeconds)
	{
		Explode(Projectile, *Definition);
	}
	return true;
}

void UBFBossProjectileComponent::Explode(FProjectile& Projectile, const UBFBossProjectileDefinition& Definition)
{
	EndFlightCue(Projectile, Definition);
	Projectile.bExploding = true;
	Projectile.ExplosionAge = 0.f;
	UE_LOG(LogBossFight, Log, TEXT("BFBossProjectile explode definition=%s id=%d point=%s radius=%.1f seconds=%.2f frame=%llu time=%.4f"), *GetNameSafe(&Definition), Projectile.Id,
		*Projectile.Landing.ToCompactString(), Definition.ExplosionRadius, Definition.ExplosionSeconds, GFrameCounter, GetWorld()->GetTimeSeconds());
	if (Definition.ExplosionCue.IsValid())
	{
		FGameplayCueParameters Parameters;
		Parameters.Location = Projectile.Landing;
		Parameters.Normal = FVector::UpVector;
		Parameters.RawMagnitude = Definition.ExplosionRadius;
		Parameters.SourceObject = &Definition;
		Parameters.Instigator = GetOwner();
		Parameters.EffectCauser = GetOwner();
		UGameplayCueManager::ExecuteGameplayCue_NonReplicated(GetOwner(), Definition.ExplosionCue, Parameters);
	}
	SweepSphere(Definition, Projectile.Id, Projectile.Landing, Projectile.Landing, Definition.ExplosionRadius);
}

void UBFBossProjectileComponent::MoveCueAnchor(FProjectile& Projectile, const FVector& From, const FVector& To)
{
	USceneComponent* Anchor = Projectile.CueAnchor.Get();
	if (!Anchor)
	{
		return;
	}
	// The flight cue's effect faces the way the sphere moves.
	const FVector Step = To - From;
	if (Step.IsNearlyZero())
	{
		Anchor->SetWorldLocation(To);
		return;
	}
	Anchor->SetWorldLocationAndRotation(To, Step.Rotation());
}

void UBFBossProjectileComponent::EndFlightCue(FProjectile& Projectile, const UBFBossProjectileDefinition& Definition)
{
	USceneComponent* Anchor = Projectile.CueAnchor.Get();
	if (!Definition.FlightCue.IsValid() || !Anchor)
	{
		return;
	}
	FGameplayCueParameters Parameters;
	Parameters.Location = Anchor->GetComponentLocation();
	Parameters.SourceObject = &Definition;
	Parameters.Instigator = GetOwner();
	Parameters.EffectCauser = GetOwner();
	Parameters.TargetAttachComponent = Anchor;
	UGameplayCueManager::RemoveGameplayCue_NonReplicated(GetOwner(), Definition.FlightCue, Parameters);
}

bool UBFBossProjectileComponent::FindWorldImpact(const FVector& From, const FVector& To, float Radius, FVector& OutCenter) const
{
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BFBossProjectileWorld), false, GetOwner());
	// Static and dynamic world objects: the Arena floor is a movable mesh on WorldDynamic (BlockAllDynamic), which a static-only
	// sweep misses.
	FCollisionObjectQueryParams Objects(FCollisionObjectQueryParams::InitType::AllStaticObjects);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	if (!GetWorld()->SweepSingleByObjectType(Hit, From, To, FQuat::Identity, Objects, FCollisionShape::MakeSphere(FMath::Max(Radius, 1.f)), Params))
	{
		return false;
	}
	OutCenter = Hit.Location;
	return true;
}

bool UBFBossProjectileComponent::SweepSphere(const UBFBossProjectileDefinition& Definition, int32 Id, const FVector& From, const FVector& To, float Radius, FVector* OutFirstHitCenter)
{
	if (Radius <= 0.f)
	{
		return false;
	}
	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BFBossProjectile), false, GetOwner());
	GetWorld()->SweepMultiByChannel(Hits, From, To, FQuat::Identity, BFCollisionChannels::HitDetection, FCollisionShape::MakeSphere(Radius), Params);
	TSet<TObjectKey<AActor>> Seen;
	bool bAnyHit = false;
	float FirstHitTime = TNumericLimits<float>::Max();
	for (const FHitResult& Hit : Hits)
	{
		AActor* Actor = Hit.GetActor();
		bool bAlreadySeen = false;
		Seen.Add(Actor, &bAlreadySeen);
		if (!Actor || Actor == GetOwner() || bAlreadySeen)
		{
			continue;
		}
		bAnyHit = true;
		if (OutFirstHitCenter && Hit.Time < FirstHitTime)
		{
			FirstHitTime = Hit.Time;
			*OutFirstHitCenter = Hit.bStartPenetrating ? From : Hit.Location;
		}
		ApplyHit(Definition, Id, Hit);
	}
	FBFBossProjectileSweepRecord& Record = RecentSweeps.AddDefaulted_GetRef();
	Record.From = From;
	Record.To = To;
	Record.Radius = Radius;
	Record.bHit = bAnyHit;
	Record.Time = GetWorld()->GetTimeSeconds();
	return bAnyHit;
}

void UBFBossProjectileComponent::ApplyHit(const UBFBossProjectileDefinition& Definition, int32 Id, const FHitResult& Hit)
{
	AActor* Target = Hit.GetActor();
	UAbilitySystemComponent* OwnASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!OwnASC || !TargetASC || !Definition.HitAttack)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	double& LastHit = LastHitTimes.FindOrAdd({ &Definition, Target }, -UE_BIG_NUMBER);
	if (!BFBossProjectileRules::CanHitAgain(LastHit, Now, Definition.MinHitInterval))
	{
		UE_LOG(LogBossFight, Verbose, TEXT("BFBossProjectile hit held definition=%s id=%d target=%s since_last=%.3f"), *GetNameSafe(&Definition), Id, *GetNameSafe(Target), Now - LastHit);
		return;
	}
	const double SinceLast = Now - LastHit;
	LastHit = Now;
	const EBFAttackHitResult Result = BFDamageApplication::ApplyAttackDamage(*OwnASC, *TargetASC, Definition.DamageEffect, *Definition.HitAttack, 1.f, &Hit);
	UE_LOG(LogBossFight, Log, TEXT("BFBossProjectile hit definition=%s id=%d target=%s hit_attack=%s result=%d since_last=%.3f point=%s frame=%llu time=%.4f"), *GetNameSafe(&Definition), Id,
		*GetNameSafe(Target), *GetNameSafe(Definition.HitAttack), static_cast<int32>(Result), SinceLast > 1.e6 ? -1.0 : SinceLast, *Hit.ImpactPoint.ToCompactString(), GFrameCounter, Now);
	if (Result != EBFAttackHitResult::Negated)
	{
		FGameplayCueParameters Parameters;
		Parameters.SourceObject = Definition.HitAttack;
		Parameters.Instigator = GetOwner();
		Parameters.EffectCauser = GetOwner();
		TargetASC->ExecuteGameplayCue(BFGameplayTags::GameplayCue_HitStop, Parameters);
	}
}
