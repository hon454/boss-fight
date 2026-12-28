#include "Combat/BFGameplayCueNotify_HitStop.h"

#include "BossFight.h"
#include "Character/BFCharacterBase.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFHitFeelSettings.h"
#include "Components/SceneComponent.h"
#include "Engine/World.h"

ABFGameplayCueNotify_HitStop::ABFGameplayCueNotify_HitStop(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
}

bool ABFGameplayCueNotify_HitStop::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	const UBFAttackDefinition* Attack = Cast<UBFAttackDefinition>(Parameters.SourceObject.Get());
	if (!MyTarget || !HitFeelSettings || !Attack)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFHitStop skipped target=%s settings=%s attack=%s"), *GetNameSafe(MyTarget), *GetNameSafe(HitFeelSettings), *GetNameSafe(Parameters.SourceObject.Get()));
		return false;
	}

	if (StoppedActor.Get() != MyTarget)
	{
		RestoreStoppedActor();
		StoppedActor = MyTarget;
		OriginalTimeDilation = MyTarget->CustomTimeDilation;

		const ABFCharacterBase* Character = Cast<ABFCharacterBase>(MyTarget);
		const AActor* CueInstigatorActor = Parameters.Instigator.Get();
		USceneComponent* ShakeTarget = Character && CueInstigatorActor && CueInstigatorActor != MyTarget ? Character->GetHitShakeComponent() : nullptr;
		ShakeComponent = ShakeTarget;
		if (ShakeTarget)
		{
			ShakeDirection = (MyTarget->GetActorLocation() - CueInstigatorActor->GetActorLocation()).GetSafeNormal2D();
		}
	}

	DurationSeconds = HitFeelSettings->GetHitStopSeconds(Attack->Weight);
	StartRealTime = GetRealTimeSeconds();
	StartFrame = static_cast<int64>(GFrameCounter);
	MyTarget->CustomTimeDilation = HitFeelSettings->HitStopTimeDilation;
	ApplyShake(0.0);
	SetActorTickEnabled(true);

	UE_LOG(LogBossFight, Log, TEXT("BFHitStop begin target=%s attack=%s weight=%s seconds=%.4f dilation=%.3f shake=%d real_time=%.4f frame=%llu global_dilation=%.3f"),
		*GetNameSafe(MyTarget), *GetNameSafe(Attack), *UEnum::GetValueAsString(Attack->Weight), DurationSeconds, MyTarget->CustomTimeDilation, ShakeComponent.IsValid() ? 1 : 0,
		StartRealTime, GFrameCounter, GetWorldSettings() ? GetWorldSettings()->TimeDilation : 1.f);
	return true;
}

void ABFGameplayCueNotify_HitStop::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!StoppedActor.IsValid())
	{
		FinishHitStop();
		return;
	}
	const double Elapsed = GetRealTimeSeconds() - StartRealTime;
	if (Elapsed >= DurationSeconds)
	{
		FinishHitStop();
		return;
	}
	ApplyShake(Elapsed);
}

void ABFGameplayCueNotify_HitStop::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RestoreStoppedActor();
	Super::EndPlay(EndPlayReason);
}

bool ABFGameplayCueNotify_HitStop::Recycle()
{
	RestoreStoppedActor();
	SetActorTickEnabled(false);
	return Super::Recycle();
}

double ABFGameplayCueNotify_HitStop::GetRealTimeSeconds() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetRealTimeSeconds() : 0.0;
}

void ABFGameplayCueNotify_HitStop::ApplyShake(double Elapsed)
{
	const USceneComponent* ShakeTarget = ShakeComponent.Get();
	if (!ShakeTarget || !HitFeelSettings)
	{
		return;
	}
	const FVector WorldOffset = HitFeelSettings->GetHitShakeOffset(ShakeDirection, static_cast<float>(Elapsed), DurationSeconds);
	const USceneComponent* Parent = ShakeTarget->GetAttachParent();
	SetShakeOffset(Parent ? Parent->GetComponentTransform().InverseTransformVectorNoScale(WorldOffset) : WorldOffset);
}

void ABFGameplayCueNotify_HitStop::SetShakeOffset(const FVector& RelativeOffset)
{
	if (USceneComponent* ShakeTarget = ShakeComponent.Get())
	{
		ShakeTarget->AddRelativeLocation(RelativeOffset - ShakeOffset);
	}
	ShakeOffset = RelativeOffset;
}

void ABFGameplayCueNotify_HitStop::FinishHitStop()
{
	const AActor* Target = StoppedActor.Get();
	const double Elapsed = GetRealTimeSeconds() - StartRealTime;
	RestoreStoppedActor();
	SetActorTickEnabled(false);
	UE_LOG(LogBossFight, Log, TEXT("BFHitStop end target=%s elapsed=%.4f seconds=%.4f frames=%lld real_time=%.4f frame=%llu"), *GetNameSafe(Target), Elapsed, DurationSeconds,
		static_cast<int64>(GFrameCounter) - StartFrame, GetRealTimeSeconds(), GFrameCounter);
	GameplayCueFinishedCallback();
}

void ABFGameplayCueNotify_HitStop::RestoreStoppedActor()
{
	if (AActor* Target = StoppedActor.Get())
	{
		Target->CustomTimeDilation = OriginalTimeDilation;
	}
	SetShakeOffset(FVector::ZeroVector);
	if (const USceneComponent* ShakeTarget = ShakeComponent.Get())
	{
		const AActor* Target = StoppedActor.Get();
		UE_LOG(LogBossFight, Log, TEXT("BFHitStop shake restored target=%s component=%s relative=%s"), *GetNameSafe(Target), *GetNameSafe(ShakeTarget),
			*ShakeTarget->GetRelativeLocation().ToString());
	}
	StoppedActor = nullptr;
	ShakeComponent = nullptr;
	OriginalTimeDilation = 1.f;
}
