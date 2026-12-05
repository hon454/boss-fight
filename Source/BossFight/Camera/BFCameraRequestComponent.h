#pragma once

#include "Components/ActorComponent.h"
#include "BFCameraRequestComponent.generated.h"

class APlayerController;
class UBFCameraSettings;

UENUM(BlueprintType)
enum class EBFCameraRig : uint8
{
	Free,
	LockOn
};

UCLASS(ClassGroup = Camera, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFCameraRequestComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	void ActivateForPlayer(APlayerController* PlayerController);

	void RequestFreeRig();
	void RequestLockOn(AActor* Target, FName PointName);
	void ClearLockOn();

	void AddStickLookInput(const FVector2D& Axis, float DeltaSeconds);
	void AddMouseLookInput(const FVector2D& Axis);

	EBFCameraRig GetRequestedRig() const { return RequestedRig; }
	AActor* GetLockOnTarget() const { return LockOnTarget.Get(); }
	FName GetLockOnPointName() const { return LockOnPointName; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<const UBFCameraSettings> Settings;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void AddLookDegrees(float YawDegrees, float PitchDegrees);
	APlayerController* GetOwningPlayerController() const;

	EBFCameraRig RequestedRig = EBFCameraRig::Free;
	TWeakObjectPtr<AActor> LockOnTarget;
	FName LockOnPointName;
	TWeakObjectPtr<AActor> CameraActor;
};
