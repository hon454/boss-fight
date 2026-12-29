#include "Combat/BFLockOnComponent.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "BossFight.h"
#include "Camera/BFCameraRequestComponent.h"
#include "Combat/BFLockOnSettings.h"
#include "Combat/BFLockOnTargeting.h"
#include "Combat/BFTargetable.h"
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
		ReleaseLockOn();
		return;
	}
	TryAcquire();
}

void UBFLockOnComponent::ReleaseLockOn()
{
	ClearLockOn();
	ExecuteCue(BFGameplayTags::GameplayCue_Player_LockOn_Release);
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

void UBFLockOnComponent::AddSwitchStickInput(float StickX)
{
	if (!Settings)
	{
		return;
	}
	const FBFLockOnSwitchInputResult Result = BFLockOnTargeting::EvaluateStickSwitchInput(SwitchInput, Settings->GetSwitchInputSettings(), StickX, GetWorld()->GetTimeSeconds());
	if (IsLockedOn())
	{
		HandleSwitchInput(Result, TEXT("stick"));
	}
}

void UBFLockOnComponent::AddSwitchMouseYaw(float YawDegrees)
{
	if (IsLockedOn() && Settings)
	{
		HandleSwitchInput(BFLockOnTargeting::EvaluateMouseSwitchInput(SwitchInput, Settings->GetSwitchInputSettings(), YawDegrees, GetWorld()->GetTimeSeconds()), TEXT("mouse"));
	}
}

void UBFLockOnComponent::HandleSwitchInput(const FBFLockOnSwitchInputResult& Result, const TCHAR* Source)
{
	if (Result.bBlockedByInterval)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFLockOn switch blocked frame=%llu source=%s reason=interval"), GFrameCounter, Source);
		return;
	}
	if (Result.Direction != EBFLockOnSwitchDirection::None)
	{
		SwitchPoint(Result.Direction, Source);
	}
}

void UBFLockOnComponent::SwitchPoint(EBFLockOnSwitchDirection Direction, const TCHAR* Source)
{
	const APlayerController* PlayerController = GetOwningPlayerController();
	AActor* CurrentTarget = Target.Get();
	if (!PlayerController || !CurrentTarget)
	{
		return;
	}

	FCandidatePoints Candidates = GatherCandidatePoints();
	const int32 CurrentIndex = Candidates.Points.IndexOfByKey(TPair<AActor*, FName>(CurrentTarget, PointName));
	const TCHAR* DirectionName = Direction == EBFLockOnSwitchDirection::Right ? TEXT("right") : TEXT("left");

	FBFLockOnSwitchQuery Query;
	Query.PlayerLocation = GetOwner()->GetActorLocation();
	PlayerController->GetPlayerViewPoint(Query.ViewLocation, Query.ViewRotation);
	Query.MaxDistance = Settings->MaxDistance;

	const int32 Selected = BFLockOnTargeting::SelectSwitchPoint(Query, Candidates.Locations, CurrentIndex, Direction);
	if (Selected == INDEX_NONE)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFLockOn switch none frame=%llu source=%s direction=%s point=%s"), GFrameCounter, Source, DirectionName, *PointName.ToString());
		return;
	}

	const FName FromPoint = PointName;
	const FString FromTarget = GetNameSafe(CurrentTarget);
	BFLockOnTargeting::MarkSwitched(SwitchInput, GetWorld()->GetTimeSeconds());
	LockTo(Candidates.Points[Selected].Key, Candidates.Points[Selected].Value);
	ExecuteCue(BFGameplayTags::GameplayCue_Player_LockOn_Switch);
	UE_LOG(LogBossFight, Log, TEXT("BFLockOn switched frame=%llu time=%.4f source=%s direction=%s from_target=%s from_point=%s target=%s point=%s location=%s"), GFrameCounter,
		GetWorld()->GetTimeSeconds(), Source, DirectionName, *FromTarget, *FromPoint.ToString(), *GetNameSafe(Target.Get()), *PointName.ToString(),
		*Candidates.Locations[Selected].ToCompactString());
}

UBFLockOnComponent::FCandidatePoints UBFLockOnComponent::GatherCandidatePoints()
{
	TArray<AActor*> Targetables;
	UGameplayStatics::GetAllActorsWithInterface(this, UBFTargetable::StaticClass(), Targetables);

	FCandidatePoints Candidates;
	for (AActor* Candidate : Targetables)
	{
		const IBFTargetable* Targetable = Cast<IBFTargetable>(Candidate);
		if (!Targetable || Candidate == GetOwner())
		{
			continue;
		}
		for (const FBFLockOnPoint& Point : Targetable->GetLockOnPoints())
		{
			Candidates.Points.Emplace(Candidate, Point.BoneName);
			Candidates.Locations.Add(BFLockOnTargeting::ResolvePointLocation(*Candidate, Point.BoneName, WarnedMissingBones));
		}
	}
	return Candidates;
}

void UBFLockOnComponent::LockTo(AActor* NewTarget, FName NewPointName)
{
	Target = NewTarget;
	PointName = NewPointName;
	bLocked = true;
	SetLockOnTag(true);
	if (UBFCameraRequestComponent* CameraRequest = GetOwner()->FindComponentByClass<UBFCameraRequestComponent>())
	{
		CameraRequest->RequestLockOn(NewTarget, NewPointName);
	}
}

bool UBFLockOnComponent::TryAcquire()
{
	const APlayerController* PlayerController = GetOwningPlayerController();
	if (!Settings || !PlayerController)
	{
		return false;
	}

	const FCandidatePoints Candidates = GatherCandidatePoints();

	FVector ViewLocation;
	FRotator ViewRotation;
	PlayerController->GetPlayerViewPoint(ViewLocation, ViewRotation);

	FBFLockOnQuery Query;
	Query.PlayerLocation = GetOwner()->GetActorLocation();
	Query.ViewLocation = ViewLocation;
	Query.ViewDirection = ViewRotation.Vector();
	Query.MaxDistance = Settings->MaxDistance;
	Query.MaxViewAngleDegrees = Settings->MaxViewAngleDegrees;

	const int32 Selected = BFLockOnTargeting::SelectTarget(Query, Candidates.Locations);
	if (Selected == INDEX_NONE)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFLockOn no target among %d points"), Candidates.Locations.Num());
		return false;
	}

	SwitchInput.MouseSamples.Reset();
	LockTo(Candidates.Points[Selected].Key, Candidates.Points[Selected].Value);
	ExecuteCue(BFGameplayTags::GameplayCue_Player_LockOn_Acquire);
	UE_LOG(LogBossFight, Log, TEXT("BFLockOn acquired frame=%llu target=%s point=%s location=%s"), GFrameCounter, *GetNameSafe(Target.Get()), *PointName.ToString(),
		*Candidates.Locations[Selected].ToCompactString());
	return true;
}

TOptional<FVector> UBFLockOnComponent::GetPointLocation() const
{
	const AActor* CurrentTarget = IsLockedOn() ? Target.Get() : nullptr;
	if (!CurrentTarget)
	{
		return TOptional<FVector>();
	}
	return BFLockOnTargeting::ResolvePointLocation(*CurrentTarget, PointName, WarnedMissingBones);
}

TOptional<float> UBFLockOnComponent::GetFacingYaw() const
{
	const TOptional<FVector> PointLocation = GetPointLocation();
	if (!PointLocation.IsSet() || !Settings)
	{
		return TOptional<float>();
	}
	return BFLockOnTargeting::GetFacingYaw(GetOwner()->GetActorLocation(), PointLocation.GetValue(), Settings->MinFacingHorizontalDistance);
}

void UBFLockOnComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!Settings)
	{
		return;
	}

	if (!bLocked || bYawHeld)
	{
		ControlYawRate = 0.f;
		return;
	}

	AActor* CurrentTarget = Target.Get();
	if (!CurrentTarget)
	{
		ReleaseLockOn();
		return;
	}

	const FVector PointLocation = BFLockOnTargeting::ResolvePointLocation(*CurrentTarget, PointName, WarnedMissingBones);
	const FVector PlayerLocation = GetOwner()->GetActorLocation();
	if (BFLockOnTargeting::IsBeyondBreakDistance(PlayerLocation, PointLocation, Settings->BreakDistance))
	{
		ReleaseLockOn();
		return;
	}

	const FBFLockOnYawDeadZoneSettings DeadZoneSettings = Settings->GetYawDeadZoneSettings();
	FBFCameraYawDeadZone DeadZone;
	DeadZone.CenterX = DeadZoneSettings.CenterX;
	const float HorizontalDistance = FVector::Dist2D(PointLocation, PlayerLocation);
	DeadZone.HalfWidth = BFLockOnTargeting::GetYawDeadZoneHalfWidth(DeadZoneSettings, HorizontalDistance);
	DeadZone.SoftWidth = DeadZoneSettings.SoftWidth;
	DeadZone.FarAlpha = BFLockOnTargeting::GetYawDeadZoneFarAlpha(DeadZoneSettings, HorizontalDistance);
	DeadZone.LeadDegreesPerSecond = BFLockOnTargeting::GetOrbitYawRate(PlayerLocation, GetOwner()->GetVelocity(), PointLocation)
		* BFLockOnTargeting::BlendTowardFar(0.f, Settings->YawLeadFractionFar, DeadZone.FarAlpha);
	DeadZone.MaxAcceleration = Settings->YawMaxAcceleration;
	UBFCameraRequestComponent* CameraRequest = GetOwner()->FindComponentByClass<UBFCameraRequestComponent>();
	if (CameraRequest)
	{
		CameraRequest->SetLockOnYawDeadZone(DeadZone);
	}

	if (APlayerController* PlayerController = GetOwningPlayerController())
	{
		FRotator ControlRotation = PlayerController->GetControlRotation();
		FBFLockOnControlYawQuery Query;
		Query.CurrentYaw = ControlRotation.Yaw;
		Query.FacingYaw = BFLockOnTargeting::GetFacingYaw(PlayerLocation, PointLocation, Settings->MinFacingHorizontalDistance);
		Query.PointScreenX = GetPointScreenX(*PlayerController, CameraRequest ? CameraRequest->CancelShake(PointLocation) : PointLocation);
		Query.DeadZoneCenterX = DeadZone.CenterX;
		Query.DeadZoneHalfWidth = DeadZone.HalfWidth;
		Query.DeadZoneSoftWidth = DeadZone.SoftWidth;
		Query.TurnSpeed = BFLockOnTargeting::BlendTowardFar(Settings->YawTurnSpeed, Settings->YawTurnSpeedFar, DeadZone.FarAlpha);
		Query.LeadDegreesPerSecond = DeadZone.LeadDegreesPerSecond;
		Query.DeltaSeconds = DeltaTime;
		const float SteppedYaw = BFLockOnTargeting::StepControlYaw(Query);
		const float WantedRate = DeltaTime > 0.f ? FMath::FindDeltaAngleDegrees(Query.CurrentYaw, SteppedYaw) / DeltaTime : 0.f;
		ControlYawRate = BFLockOnTargeting::LimitYawRate(WantedRate, ControlYawRate, DeadZone.MaxAcceleration, Settings->YawMaxDegreesPerSecond, DeltaTime);
		ControlRotation.Yaw = DeltaTime > 0.f ? FRotator::NormalizeAxis(Query.CurrentYaw + ControlYawRate * DeltaTime) : SteppedYaw;
		PlayerController->SetControlRotation(ControlRotation);
	}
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

void UBFLockOnComponent::ExecuteCue(const FGameplayTag& CueTag) const
{
	if (UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		AbilitySystem->ExecuteGameplayCue(CueTag);
	}
}

TOptional<double> UBFLockOnComponent::GetPointScreenX(const APlayerController& PlayerController, const FVector& PointLocation)
{
	int32 ViewportX = 0;
	int32 ViewportY = 0;
	PlayerController.GetViewportSize(ViewportX, ViewportY);
	FVector2D ScreenPosition;
	if (ViewportX <= 0 || !PlayerController.ProjectWorldLocationToScreen(PointLocation, ScreenPosition))
	{
		return TOptional<double>();
	}
	return ScreenPosition.X / ViewportX;
}

APlayerController* UBFLockOnComponent::GetOwningPlayerController() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
}
