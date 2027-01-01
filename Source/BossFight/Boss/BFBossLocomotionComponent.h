#pragma once

#include "Boss/BFBossAim.h"
#include "Boss/BFBossDive.h"
#include "Boss/BFBossLocomotionSettings.h"
#include "Boss/BFBossTurnCurve.h"
#include "Components/ActorComponent.h"
#include "BFBossLocomotionComponent.generated.h"

class AAIController;
class UAnimInstance;
class UAnimMontage;
class UCharacterMovementComponent;
class UMotionWarpingComponent;
class USkeletalMeshComponent;

UENUM(BlueprintType)
enum class EBFBossMoveResult : uint8
{
	Busy,
	Moving,
	Turning,
	Arrived
};

UCLASS(ClassGroup = Boss, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFBossLocomotionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFBossLocomotionComponent();

	// Walks toward the target until it is StopDistance away. Call it every tick of the walk.
	UFUNCTION(BlueprintCallable, Category = "Boss")
	EBFBossMoveResult MoveToward(const AActor* Target, float StopDistance);
	// Walks toward the place until the boss is level with it. Call it every tick of the walk.
	EBFBossMoveResult MoveTowardPlace(const FVector& Place);
	// Starts one turn in place toward the target. The turn runs until IsTurning is false. A turn already running goes on.
	UFUNCTION(BlueprintCallable, Category = "Boss")
	EBFBossMoveResult TurnToward(const AActor* Target);
	EBFBossMoveResult TurnTowardPlace(const FVector& Place);
	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool IsTurning() const;
	UFUNCTION(BlueprintCallable, Category = "Boss")
	void StopMoving();
	// Puts the locomotion back as it was before the fight, for a retry.
	void ResetForRetry();

	// TrackingRate comes from the attack; 0 keeps the boss from turning toward the target. HitTrackingRate is the turn rate
	// after the facing locks; 0 holds the locked facing.
	void BeginAttackTracking(const AActor* Target, float AimYawDegrees, float TrackingRate, float HitTrackingRate = 0.f);
	// Holds the facing until Montage reaches TrackingStart and locks it once Montage reaches LockPosition (montage seconds). Checked every
	// tick while tracking.
	void SetFacingLockPosition(const UAnimMontage* Montage, float LockPosition, float TrackingStart = 0.f);
	// Turns by InTurnCurve instead of at the constant tracking rate, and slows down over the last yaw (see SlowTowardAim).
	void SetTurnCurve(const FBFBossTurnCurve& InTurnCurve, float InTurnEaseSeconds);
	// Ends the turn after the facing lock (see HitTurnRate). Montage seconds.
	void SetHitTrackingEnd(float InHitSlowdownStart, float InHitTrackingEnd);
	// Moves the boss onto the tracked target through the motion warping windows of the montage that locks the facing. The way follows the
	// target until the facing locks.
	void BeginDive(const FBFBossDive& InDive);
	// Aims each strike of the montage that locks the facing at the tracked target, also after the facing locks. The aims lock in their order.
	void BeginAims(TConstArrayView<FBFBossAim> InAims);
	void LockFacing();
	void EndAttackTracking();
	bool IsFacingLocked() const { return bFacingLocked; }
	// True while the boss plays a montage that is not its walk or one of its turns.
	bool IsOtherMontageActive() const;

	UFUNCTION(BlueprintCallable, Category = "Boss")
	float GetSignedYawTo(const AActor* Target) const;
	float GetSignedYawToPlace(const FVector& Place) const;
	UFUNCTION(BlueprintCallable, Category = "Boss")
	float GetDistanceTo(const AActor* Target) const;
	const UBFBossLocomotionSettings* GetSettings() const { return Settings; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Locomotion")
	TObjectPtr<const UBFBossLocomotionSettings> Settings;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;

private:
	bool CanMove() const;
	float GetTrackingRate(float Position, float DeltaTime) const;
	void ResetTurnTiming();
	EBFBossMoveResult Walk(float DistanceLeft);
	EBFBossMoveResult Turn(float SignedYaw);
	USkeletalMeshComponent* GetMesh() const;
	UAnimInstance* GetAnimInstance() const;
	UCharacterMovementComponent* GetMovement() const;
	UMotionWarpingComponent* GetMotionWarping() const;
	AAIController* GetAIController() const;
	void SetRotationRate(float DegreesPerSecond) const;
	void SetFocus(const AActor* Target) const;
	void SetAimedFocus(const AActor* Target, float AimYawDegrees) const;
	bool IsPlaying(const UAnimMontage* Montage) const;
	bool IsOwnerDead() const;
	bool IsTurnMontage(const UAnimMontage* Montage) const;
	void StartWalk();
	void StopWalk();
	// Until the stopped walk has blended out, a paw that it still held in the air makes the sound and the dust of a light step as it comes down.
	void BeginPawWatch();
	void EndPawWatch();
	void UpdatePawWatch();
	float GetPawRise(const FBFBossPaw& Paw) const;
	bool StartTurn(float SignedYaw);
	void UpdateTurnWarp();
	void UpdateDiveWarp();
	void EndDive();
	void UpdateAimWarps(float Position);
	void EndAims();

	bool bFacingLocked = false;
	float TrackingRate = 0.f;
	float HitTrackingRate = 0.f;
	TWeakObjectPtr<const AActor> TrackedTarget;
	float TrackedAimYaw = 0.f;
	TWeakObjectPtr<const UAnimMontage> LockMontage;
	float LockPosition = -1.f;
	float TrackingStart = 0.f;
	FBFBossTurnCurve TurnCurve;
	float TurnEaseSeconds = 0.f;
	float HitSlowdownStart = 0.f;
	float HitTrackingEnd = 0.f;
	FBFBossDive Dive;
	TArray<FBFBossAim> Aims;
	// For each aim, where the clip alone leaves the root at the end of the aim's window. Fixed when that window opens, so that the limits of the
	// aim count from the clip's own way.
	TArray<FTransform> AimClipEnds;
	int32 NextAim = 0;
	TWeakObjectPtr<const UAnimMontage> TurnMontage;
	float TurnStartYaw = 0.f;
	// Set once when the turn montage starts. The target's later movement does not change it; a new turn is chosen after this one.
	float TurnWarpYaw = 0.f;
	struct FWatchedPaw
	{
		FBFBossPaw Paw;
		bool bInTheAir = false;
	};
	TArray<FWatchedPaw, TInlineAllocator<4>> WatchedPaws;
	FDelegateHandle PoseFinalizedHandle;
};
