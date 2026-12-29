#pragma once

#include "Boss/BFBossBodyPushOutRules.h"
#include "Components/ActorComponent.h"
#include "BFBossBodyPushOutComponent.generated.h"

class ACharacter;
class UBFBossBodyPushOutSettings;
class USkeletalMeshComponent;

enum class EBFFlinchBodies : uint8
{
	Without,
	With
};

// Moves the player out of the boss's physics asset bodies after the boss's pose and before the player's own movement.
UCLASS(ClassGroup = Boss, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFBossBodyPushOutComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFBossBodyPushOutComponent();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Push Out")
	TObjectPtr<const UBFBossBodyPushOutSettings> Settings;

	// Returns the distance the character was moved.
	float PushOut(ACharacter& Character, float DeltaSeconds);

	// The bodies that block a character, at the mesh's current pose. They push from where the animation has them, so a flinch does not
	// push the player.
	void GetBlockingBodies(TArray<FBFPushBody>& OutBodies, EBFFlinchBodies Flinch = EBFFlinchBodies::Without) const;

	// Until the source closes its window, the bodies on Bones and on the bones below them block the player but do not push him (UBFAnimNotifyState_BossNoPush).
	void OpenNoPushWindow(const UObject& Source, TConstArrayView<FName> Bones);
	void CloseNoPushWindow(const UObject& Source);

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Follow(ACharacter* Character);
	void MoveAgainstWorld(ACharacter& Character, const FVector& Push) const;
	void SetMovesThroughBoss(ACharacter& Character, bool bMovesThrough);
	USkeletalMeshComponent* GetBossMesh() const;

	void MeasureMotion(TArray<FBFPushBody>& Bodies);
	int32 GetHitWindowSerial() const;
	void EndNoPushWindows(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule);
	FVector ChoosePush(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, float DeltaSeconds);
	void ForgetMotion();
	void LogPush(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, const FVector& Moved, float DeltaSeconds) const;

	// The parts over the player that do not push.
	void LogHeld(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule) const;
	FString DescribeContact(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule) const;

	TWeakObjectPtr<ACharacter> Followed;
	TArray<FBFNoPushWindow> NoPushWindows;
	FVector PreviousLocation = FVector::ZeroVector;
	TArray<FBFPushBody> PreviousBodies;
	EBFPushExit HeldExit = EBFPushExit::None;
	FVector HeldDirection = FVector::ZeroVector;
	float SecondsSinceContact = 0.f;
	bool bMovesThroughBoss = false;
};
