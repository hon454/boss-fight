#pragma once

#include "GameplayCueNotify_Actor.h"
#include "BFGameplayCueNotify_HitStop.generated.h"

class UBFHitFeelSettings;
class USceneComponent;

UCLASS(Abstract)
class BOSSFIGHT_API ABFGameplayCueNotify_HitStop : public AGameplayCueNotify_Actor
{
	GENERATED_BODY()

public:
	ABFGameplayCueNotify_HitStop(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool Recycle() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Feel")
	TObjectPtr<const UBFHitFeelSettings> HitFeelSettings;

private:
	double GetRealTimeSeconds() const;
	void ApplyShake(double Elapsed);
	// The shake adds only its own offset: the fall of a dying boss moves the same component.
	void SetShakeOffset(const FVector& RelativeOffset);
	void FinishHitStop();
	void RestoreStoppedActor();

	TWeakObjectPtr<AActor> StoppedActor;
	TWeakObjectPtr<USceneComponent> ShakeComponent;
	FVector ShakeOffset = FVector::ZeroVector;
	FVector ShakeDirection = FVector::ZeroVector;
	float OriginalTimeDilation = 1.f;
	float DurationSeconds = 0.f;
	double StartRealTime = 0.0;
	int64 StartFrame = 0;
};
