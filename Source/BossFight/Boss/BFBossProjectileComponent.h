#pragma once

#include "Components/ActorComponent.h"
#include "UObject/ObjectKey.h"
#include "BFBossProjectileComponent.generated.h"

class UBFBossProjectileDefinition;
class USceneComponent;
class USkeletalMeshComponent;
struct FHitResult;

// One sphere sweep a boss projectile made, kept for a short while for the developer overlay (bf.Overlay.BossProjectiles).
struct FBFBossProjectileSweepRecord
{
	FVector From = FVector::ZeroVector;
	FVector To = FVector::ZeroVector;
	float Radius = 0.f;
	bool bHit = false;
	double Time = 0.0;
};

// Flies the hit spheres a boss sends out of its body (breath spheres, fireballs and their explosions) and applies their
// hits. Emit notifies on the attack montages start and stop the emitters.
UCLASS(ClassGroup = Boss, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFBossProjectileComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFBossProjectileComponent();

	// The Niagara parameter that fades a flight cue past the end of its range (UBFBossProjectileDefinition::FlightFadeSeconds).
	static const FName FlightFadeParameter;

	// Sends one sphere now (UBFAnimNotify_BossProjectile).
	void LaunchOnce(const UBFBossProjectileDefinition* Definition, USkeletalMeshComponent* Mesh);
	void BeginEmitting(const UBFBossProjectileDefinition* Definition, USkeletalMeshComponent* Mesh);
	void EndEmitting(const UBFBossProjectileDefinition* Definition);
	void StopEmitting();
	// Puts the component back as it was before the fight, for a retry.
	void ClearAll();
	// Starts a new boss attack: earlier hits no longer hold back the next ones.
	void ResetHitHistory();

	int32 GetLiveProjectileCount() const { return Projectiles.Num(); }
	// The sweeps of the last RecentSweepSeconds, oldest first.
	TConstArrayView<FBFBossProjectileSweepRecord> GetRecentSweeps() const { return RecentSweeps; }
	static constexpr double RecentSweepSeconds = 0.5;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	struct FEmitter
	{
		TWeakObjectPtr<const UBFBossProjectileDefinition> Definition;
		TWeakObjectPtr<USkeletalMeshComponent> Mesh;
		float Age = 0.f;
	};

	struct FProjectile
	{
		TWeakObjectPtr<const UBFBossProjectileDefinition> Definition;
		int32 Id = 0;
		FVector Origin = FVector::ZeroVector;
		FVector Direction = FVector::ForwardVector;
		FVector Landing = FVector::ZeroVector;
		float Age = 0.f;
		bool bExploding = false;
		float ExplosionAge = 0.f;
		// Past its range. It hits nothing, and its flight cue flies on and fades.
		bool bFading = false;
		TWeakObjectPtr<USceneComponent> CueAnchor;
	};

	// Sends the definition's spheres of one moment: one, or a fan of them.
	void Launch(const UBFBossProjectileDefinition& Definition, USkeletalMeshComponent& Mesh);
	void LaunchSphere(const UBFBossProjectileDefinition& Definition, const FVector& Origin, const FVector& Direction, const FVector& Landing);
	// Advances one projectile by DeltaTime. False once it is spent.
	bool Advance(FProjectile& Projectile, float DeltaTime);
	// Applies the hits of a sphere moving From To. True if it touched a target; OutFirstHitCenter is then the sphere's center at
	// the first touch.
	bool SweepSphere(const UBFBossProjectileDefinition& Definition, int32 Id, const FVector& From, const FVector& To, float Radius, FVector* OutFirstHitCenter = nullptr);
	// Where a sphere moving From To first touches the world, as the sphere's center. False if it does not.
	bool FindWorldImpact(const FVector& From, const FVector& To, float Radius, FVector& OutCenter) const;
	FVector FindTargetAimPoint(const UBFBossProjectileDefinition& Definition) const;
	void ApplyHit(const UBFBossProjectileDefinition& Definition, int32 Id, const FHitResult& Hit);
	void Explode(FProjectile& Projectile, const UBFBossProjectileDefinition& Definition);
	void MoveCueAnchor(FProjectile& Projectile, const FVector& From, const FVector& To);
	void EndFlightCue(FProjectile& Projectile, const UBFBossProjectileDefinition& Definition);
	FVector FindLandingPoint() const;

	TArray<FEmitter> Emitters;
	TArray<FProjectile> Projectiles;
	TMap<TPair<TObjectKey<UBFBossProjectileDefinition>, TObjectKey<AActor>>, double> LastHitTimes;
	TArray<FBFBossProjectileSweepRecord> RecentSweeps;
	int32 NextId = 0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> CueAnchors;
};
