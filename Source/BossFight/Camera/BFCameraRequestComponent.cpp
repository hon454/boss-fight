#include "Camera/BFCameraRequestComponent.h"

#include "BossFight.h"
#include "Camera/BFCameraSettings.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SceneComponent.h"
#include "Core/CameraEvaluationContext.h"
#include "Core/CameraSystemEvaluator.h"
#include "Engine/World.h"
#include "GameFramework/GameplayCameraActor.h"
#include "GameFramework/GameplayCameraComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

void UBFCameraRequestComponent::ActivateForPlayer(APlayerController* PlayerController)
{
	UWorld* World = GetWorld();
	if (!PlayerController || !World || !Settings || !Settings->CameraAsset)
	{
		return;
	}

	if (AActor* Previous = CameraActor.Get())
	{
		Previous->Destroy();
	}

	AGameplayCameraActor* NewCameraActor = World->SpawnActorDeferred<AGameplayCameraActor>(AGameplayCameraActor::StaticClass(), FTransform::Identity, GetOwner());
	UGameplayCameraComponent* CameraComponent = NewCameraActor->GetCameraComponent();
	CameraComponent->CameraReference.SetCameraAsset(Settings->CameraAsset);
	CameraComponent->bSetControlRotationWhenViewTarget = false;
	NewCameraActor->FinishSpawning(FTransform::Identity);
	CameraComponent->ActivateCameraForPlayerController(PlayerController);
	CameraActor = NewCameraActor;
	UE_LOG(LogBossFight, Log, TEXT("BFCameraRequest activated %s for %s"), *GetNameSafe(NewCameraActor), *GetNameSafe(PlayerController));
}

void UBFCameraRequestComponent::RequestFreeRig()
{
	RequestedRig = EBFCameraRig::Free;
	UE_LOG(LogBossFight, Log, TEXT("BFCameraRequest free rig frame=%llu"), GFrameCounter);
}

void UBFCameraRequestComponent::RequestLockOn(AActor* Target, FName PointName)
{
	if (!Target)
	{
		ClearLockOn();
		return;
	}
	LockOnTarget = Target;
	LockOnPointName = PointName;
	RequestedRig = EBFCameraRig::LockOn;
	UE_LOG(LogBossFight, Log, TEXT("BFCameraRequest lock-on frame=%llu target=%s point=%s"), GFrameCounter, *GetNameSafe(Target), *PointName.ToString());
}

void UBFCameraRequestComponent::ClearLockOn()
{
	LockOnTarget.Reset();
	LockOnPointName = NAME_None;
	LockOnYawDeadZone = FBFCameraYawDeadZone();
	RequestFreeRig();
}

void UBFCameraRequestComponent::CutToPawn()
{
	if (UGameplayCameraComponent* CameraComponent = GetCameraComponent())
	{
		// The component cuts only for a teleport of its own. A real move of the camera actor would send none when the actor is there already.
		CameraComponent->OnUpdateTransform(EUpdateTransformFlags::None, ETeleportType::TeleportPhysics);
	}
	const APlayerController* PlayerController = GetOwningPlayerController();
	if (PlayerController && PlayerController->PlayerCameraManager)
	{
		PlayerController->PlayerCameraManager->StopAllCameraShakes(true);
	}
}

FVector UBFCameraRequestComponent::CancelShake(const FVector& Point) const
{
	const APlayerController* PlayerController = GetOwningPlayerController();
	const APlayerCameraManager* CameraManager = PlayerController ? PlayerController->PlayerCameraManager.Get() : nullptr;
	UGameplayCameraComponent* CameraComponent = GetCameraComponent();
	const TSharedPtr<const UE::Cameras::FCameraSystemEvaluator> Evaluator = CameraComponent ? CameraComponent->GetCameraSystemEvaluator() : nullptr;
	if (!CameraManager || !Evaluator || CameraManager->ViewTarget.Target != CameraActor.Get() || CameraManager->PendingViewTarget.Target)
	{
		return Point;
	}
	const FCameraPose& Steady = Evaluator->GetEvaluatedResult().CameraPose;
	const FTransform OnScreen(CameraManager->GetCameraRotation(), CameraManager->GetCameraLocation());
	return OnScreen.TransformPositionNoScale(FTransform(Steady.GetRotation(), Steady.GetLocation()).InverseTransformPositionNoScale(Point));
}

bool UBFCameraRequestComponent::WasLastUpdateCut() const
{
	const UGameplayCameraComponent* CameraComponent = GetCameraComponent();
	const TSharedPtr<const UE::Cameras::FCameraEvaluationContext> Context = CameraComponent ? CameraComponent->GetEvaluationContext() : nullptr;
	return Context && Context->GetInitialResult().bIsCameraCut;
}

UGameplayCameraComponent* UBFCameraRequestComponent::GetCameraComponent() const
{
	const AGameplayCameraActor* GameplayCamera = Cast<AGameplayCameraActor>(CameraActor.Get());
	return GameplayCamera ? GameplayCamera->GetCameraComponent() : nullptr;
}

AActor* UBFCameraRequestComponent::PlaceLockOnMark(const FVector& Location)
{
	AActor* Mark = LockOnMark.Get();
	if (!Mark)
	{
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.ObjectFlags |= RF_Transient;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Mark = GetWorld()->SpawnActor<AActor>(Params);
		if (!Mark)
		{
			return nullptr;
		}
		USceneComponent* Root = NewObject<USceneComponent>(Mark);
		Mark->SetRootComponent(Root);
		Root->RegisterComponent();
		LockOnMark = Mark;
	}
	Mark->SetActorLocation(Location);
	return Mark;
}

void UBFCameraRequestComponent::AddStickLookInput(const FVector2D& Axis, float DeltaSeconds)
{
	if (Settings)
	{
		AddLookDegrees(Axis.X * Settings->StickYawRate * DeltaSeconds, Axis.Y * Settings->StickPitchRate * DeltaSeconds);
	}
}

void UBFCameraRequestComponent::AddMouseLookInput(const FVector2D& Axis)
{
	if (Settings)
	{
		AddLookDegrees(Axis.X * Settings->MouseYawDegreesPerUnit, Axis.Y * Settings->MousePitchDegreesPerUnit);
	}
}

void UBFCameraRequestComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AActor* Existing = CameraActor.Get())
	{
		Existing->Destroy();
	}
	if (AActor* Mark = LockOnMark.Get())
	{
		Mark->Destroy();
	}
	Super::EndPlay(EndPlayReason);
}

void UBFCameraRequestComponent::AddLookDegrees(float YawDegrees, float PitchDegrees)
{
	APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController || RequestedRig == EBFCameraRig::LockOn)
	{
		return;
	}

	FRotator Rotation = PlayerController->GetControlRotation();
	Rotation.Yaw = FRotator::NormalizeAxis(Rotation.Yaw + YawDegrees);
	Rotation.Pitch = FMath::Clamp(FRotator::NormalizeAxis(Rotation.Pitch + PitchDegrees), Settings->PitchMin, Settings->PitchMax);
	Rotation.Roll = 0.f;
	PlayerController->SetControlRotation(Rotation);
}

APlayerController* UBFCameraRequestComponent::GetOwningPlayerController() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
}
