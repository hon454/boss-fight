#pragma once

#include "Components/ActorComponent.h"
#include "BFBossDeathFallComponent.generated.h"

class ACharacter;
class UBFBossLocomotionSettings;

// The boss's jumps are in its clips: the capsule stays on the floor and only the pose is high up. The death clip starts on the floor, so a
// boss that dies in the air is lowered here by gravity while the death clip plays.
UCLASS(ClassGroup = Boss, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFBossDeathFallComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFBossDeathFallComponent();

	// Call it as the boss dies. Does nothing while a foot is near the floor.
	void BeginFall();
	void ResetForRetry();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	const UBFBossLocomotionSettings* GetSettings() const;
	ACharacter* GetCharacter() const;
	// Above the floor, in the pose alone, without the lift of the fall.
	float GetPoseHeight(FName Bone) const;
	bool IsPoseInTheAir() const;
	void SetLift(float Lift) const;
	void Glide(float DeltaTime);

	bool bFalling = false;
	// Of the body bone, above the floor.
	float BodyHeight = 0.f;
	float UpSpeed = 0.f;
	FVector GlideVelocity = FVector::ZeroVector;
	float FallSeconds = 0.f;
};
