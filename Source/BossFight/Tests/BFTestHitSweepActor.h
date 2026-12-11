#pragma once

#if WITH_EDITOR

#include "AbilitySystemInterface.h"
#include "Combat/BFDamageApplication.h"
#include "Combat/BFHitDirection.h"
#include "GameFramework/Actor.h"
#include "BFTestHitSweepActor.generated.h"

class UBFAbilitySystemComponent;
class UBFAttackDefinition;
class UBFCombatAttributeSet;
class UGameplayEffect;
struct FGameplayEventData;

UCLASS(NotBlueprintable)
class ABFTestHitSweepActor : public AActor, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ABFTestHitSweepActor();

	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable, Category = "Test Hit Sweep")
	void Configure(const UBFAttackDefinition* InAttackDefinition, TSubclassOf<UGameplayEffect> InDamageEffect, float InAttackPower, FVector InSweepStart, FVector InSweepEnd,
		float InRadius, float InFirstFireDelaySeconds, float InIntervalSeconds, float InDebugDrawSeconds);

	UFUNCTION(BlueprintCallable, Category = "Test Hit Sweep")
	void Follow(AActor* InTarget, EBFHitDirection InDirection, bool bInRotateDirection);

	UFUNCTION(BlueprintCallable, Category = "Test Hit Sweep")
	int32 FireSweep();

	static FVector GetChestPoint(const AActor& Target);

	UFUNCTION(BlueprintCallable, Category = "Test Hit Sweep")
	AActor* GetLastHitTarget() const { return LastHitTarget.Get(); }

	UFUNCTION(BlueprintCallable, Category = "Test Hit Sweep")
	FName GetLastHitBoneName() const { return LastHitBoneName; }

	UFUNCTION(BlueprintCallable, Category = "Test Hit Sweep")
	int32 GetFireCount() const { return FireCount; }

	UFUNCTION(BlueprintCallable, Category = "Test Hit Sweep")
	int32 GetHitEventCount() const { return HitEventCount; }

	UFUNCTION(BlueprintCallable, Category = "Test Hit Sweep")
	bool WasLastHitNegated() const { return bLastHitNegated; }

	UFUNCTION(BlueprintCallable, Category = "Test Hit Sweep")
	bool WasLastHitGuarded() const { return bLastHitGuarded; }

	TObjectPtr<UBFAttackDefinition> AttackDefinition;
	TObjectPtr<UClass> DamageEffect;
	float AttackPower = 0.f;
	FVector SweepStart = FVector::ZeroVector;
	FVector SweepEnd = FVector::ZeroVector;
	float Radius = 0.f;
	float FirstFireDelaySeconds = 0.f;
	float IntervalSeconds = 0.f;
	float DebugDrawSeconds = 0.f;

	TWeakObjectPtr<AActor> LastHitTarget;
	FName LastHitBoneName;
	int32 FireCount = 0;
	int32 HitEventCount = 0;
	bool bLastHitNegated = false;
	bool bLastHitGuarded = false;

	TWeakObjectPtr<AActor> FollowTarget;
	EBFHitDirection FollowDirection = EBFHitDirection::Front;
	bool bRotateDirection = false;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void PlaceAroundFollowTarget();
	void OnHitEvent(const FGameplayEventData* Payload);
	EBFAttackHitResult ApplyDamage(UAbilitySystemComponent& TargetASC, const FHitResult* Hit) const;
	void ExecuteHitStop(UAbilitySystemComponent& TargetASC) const;

	TObjectPtr<UBFAbilitySystemComponent> AbilitySystemComponent;
	TObjectPtr<UBFCombatAttributeSet> CombatAttributes;

	FDelegateHandle HitEventHandle;
	float SecondsUntilFire = 0.f;
};

#endif
