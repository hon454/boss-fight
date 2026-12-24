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

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	void Follow(ACharacter* Character);
	void MoveAgainstWorld(ACharacter& Character, const FVector& Push) const;
	void SetMovesThroughBoss(ACharacter& Character, bool bMovesThrough);
	USkeletalMeshComponent* GetBossMesh() const;
	bool IsBossAttacking() const;

	FVector ChoosePush(TArray<FBFPushBody>& Bodies, const FBFPushCapsule& Capsule, float DeltaSeconds);
	void ForgetMotion();

	TWeakObjectPtr<ACharacter> Followed;
	TArray<FBFPushBody> PreviousBodies;
	EBFPushExit HeldExit = EBFPushExit::None;
	float SecondsSinceContact = 0.f;
	FVector EarlyVelocity = FVector::ZeroVector;
	bool bMovesThroughBoss = false;
};
