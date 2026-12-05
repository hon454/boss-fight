#include "Combat/BFLockOnComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "BossFight.h"
#include "Camera/BFCameraRequestComponent.h"
#include "Combat/BFLockOnSettings.h"
#include "Combat/BFLockOnTargeting.h"
#include "Combat/BFTargetable.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

UBFLockOnComponent::UBFLockOnComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UBFLockOnComponent::ToggleLockOn()
{
	if (IsLockedOn())
	{
		ClearLockOn();
		return;
	}
	TryAcquire();
}

void UBFLockOnComponent::ClearLockOn()
{
	const bool bWasLockedOn = bLocked;
	bLocked = false;
	Target.Reset();
	PointName = NAME_None;
	SetLockOnTag(false);
	if (UBFCameraRequestComponent* CameraRequest = GetOwner()->FindComponentByClass<UBFCameraRequestComponent>())
	{
		CameraRequest->ClearLockOn();
	}
	if (bWasLockedOn)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFLockOn released frame=%llu"), GFrameCounter);
	}
}

bool UBFLockOnComponent::TryAcquire()
{
	const APlayerController* PlayerController = GetOwningPlayerController();
	if (!Settings || !PlayerController)
	{
		return false;
	}

	TArray<AActor*> Targetables;
	UGameplayStatics::GetAllActorsWithInterface(this, UBFTargetable::StaticClass(), Targetables);

	TArray<TPair<AActor*, FName>> Points;
	TArray<FVector> PointLocations;
	for (AActor* Candidate : Targetables)
	{
		const IBFTargetable* Targetable = Cast<IBFTargetable>(Candidate);
		if (!Targetable || Candidate == GetOwner())
		{
			continue;
		}
		for (const FBFLockOnPoint& Point : Targetable->GetLockOnPoints())
		{
			Points.Emplace(Candidate, Point.SocketName);
			PointLocations.Add(BFLockOnTargeting::GetPointLocation(*Candidate, Point.SocketName));
		}
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);

	FBFLockOnQuery Query;
	Query.PlayerLocation = GetOwner()->GetActorLocation();
	Query.ViewLocation = ViewLocation;
	Query.ViewDirection = ViewRotation.Vector();
	Query.MaxDistance = Settings->MaxDistance;
	Query.MaxViewAngleDegrees = Settings->MaxViewAngleDegrees;

	const int32 Selected = BFLockOnTargeting::SelectTarget(Query, PointLocations);
	if (Selected == INDEX_NONE)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFLockOn no target among %d points"), PointLocations.Num());
		return false;
	}

	Target = Points[Selected].Key;
	PointName = Points[Selected].Value;
	bLocked = true;
	SetLockOnTag(true);
	if (UBFCameraRequestComponent* CameraRequest = GetOwner()->FindComponentByClass<UBFCameraRequestComponent>())
	{
		CameraRequest->RequestLockOn(Target.Get(), PointName);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFLockOn acquired frame=%llu target=%s point=%s"), GFrameCounter, *GetNameSafe(Target.Get()), *PointName.ToString());
	return true;
}

void UBFLockOnComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Settings)
	{
		return;
	}

	if (!bLocked)
	{
		return;
	}

	AActor* CurrentTarget = Target.Get();
	if (!CurrentTarget)
	{
		ClearLockOn();
		return;
	}

	const FVector PointLocation = BFLockOnTargeting::GetPointLocation(*CurrentTarget, PointName);
	const FVector PlayerLocation = GetOwner()->GetActorLocation();
	if (BFLockOnTargeting::IsBeyondBreakDistance(PlayerLocation, PointLocation, Settings->BreakDistance))
	{
		ClearLockOn();
		return;
	}

	if (APlayerController* PlayerController = GetOwningPlayerController())
	{
		FRotator ControlRotation = PlayerController->GetControlRotation();
		const float TargetYaw = (PointLocation - PlayerLocation).Rotation().Yaw;
		ControlRotation.Yaw = BFLockOnTargeting::TurnYawToward(ControlRotation.Yaw, TargetYaw, Settings->YawTurnSpeed, DeltaTime);
		PlayerController->SetControlRotation(ControlRotation);
	}

#if ENABLE_DRAW_DEBUG
	DrawDebugSphere(GetWorld(), PointLocation, Settings->MarkerRadius, 12, Settings->MarkerColor, false, -1.f, SDPG_Foreground);
#endif
}

void UBFLockOnComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	bLocked = false;
	Target.Reset();
	PointName = NAME_None;
	Super::EndPlay(EndPlayReason);
}

void UBFLockOnComponent::SetLockOnTag(bool bLockedOn) const
{
	UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!AbilitySystem)
	{
		return;
	}
	AbilitySystem->SetLooseGameplayTagCount(BFGameplayTags::State_LockOn, bLockedOn ? 1 : 0);
}

APlayerController* UBFLockOnComponent::GetOwningPlayerController() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
}
