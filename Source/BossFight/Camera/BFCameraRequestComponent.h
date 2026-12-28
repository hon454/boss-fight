#pragma once

#include "Components/ActorComponent.h"
#include "BFCameraRequestComponent.generated.h"

class APlayerController;
class UBFCameraSettings;
class UGameplayCameraComponent;

UENUM(BlueprintType)
enum class EBFCameraRig : uint8
{
	Free,
	LockOn
};

struct FBFCameraYawDeadZone
{
	float CenterX = 0.5f;
	float HalfWidth = 0.f;
	float SoftWidth = 0.f;
	float FarAlpha = 0.f;
	float LeadDegreesPerSecond = 0.f;
	float MaxAcceleration = 0.f;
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
	// For a pawn that was just teleported: the camera goes with it in one frame instead of flying after it, and leaves its shakes behind.
	void CutToPawn();
	// Where a point has to be for the camera on screen to show it where the camera without its shakes shows it.
	FVector CancelShake(const FVector& Point) const;
	// Whether the camera cut in its last tick, where it also evaluates.
	bool WasLastUpdateCut() const;
	void SetLockOnYawDeadZone(const FBFCameraYawDeadZone& DeadZone) { LockOnYawDeadZone = DeadZone; }

	void AddStickLookInput(const FVector2D& Axis, float DeltaSeconds);
	void AddMouseLookInput(const FVector2D& Axis);

	EBFCameraRig GetRequestedRig() const { return RequestedRig; }
	AActor* GetLockOnTarget() const { return LockOnTarget.Get(); }
	FName GetLockOnPointName() const { return LockOnPointName; }
	// An invisible actor at Location that the lock-on rig looks at. The rig reads places from actors and bones only, and a bone
	// shakes when its owner is hit.
	AActor* PlaceLockOnMark(const FVector& Location);
	const FBFCameraYawDeadZone& GetLockOnYawDeadZone() const { return LockOnYawDeadZone; }

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")
	TObjectPtr<const UBFCameraSettings> Settings;

private:
	UGameplayCameraComponent* GetCameraComponent() const;
	void AddLookDegrees(float YawDegrees, float PitchDegrees);
	APlayerController* GetOwningPlayerController() const;

	EBFCameraRig RequestedRig = EBFCameraRig::Free;
	TWeakObjectPtr<AActor> LockOnTarget;
	FName LockOnPointName;
	FBFCameraYawDeadZone LockOnYawDeadZone;
	TWeakObjectPtr<AActor> CameraActor;
	TWeakObjectPtr<AActor> LockOnMark;
};
