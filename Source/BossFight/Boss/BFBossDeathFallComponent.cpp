#include "Boss/BFBossDeathFallComponent.h"

#include "Algo/Transform.h"
#include "Boss/BFBossDeathFallRules.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossLocomotionSettings.h"
#include "BossFight.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

UBFBossDeathFallComponent::UBFBossDeathFallComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UBFBossDeathFallComponent::BeginPlay()
{
	Super::BeginPlay();

	if (const ACharacter* Character = GetCharacter())
	{
		AddTickPrerequisiteComponent(Character->GetMesh());
	}
}

ACharacter* UBFBossDeathFallComponent::GetCharacter() const
{
	return Cast<ACharacter>(GetOwner());
}

const UBFBossLocomotionSettings* UBFBossDeathFallComponent::GetSettings() const
{
	const UBFBossLocomotionComponent* Locomotion = GetOwner()->FindComponentByClass<UBFBossLocomotionComponent>();
	return Locomotion ? Locomotion->GetSettings() : nullptr;
}

float UBFBossDeathFallComponent::GetPoseHeight(FName Bone) const
{
	// The mesh's origin is on the floor.
	const USkeletalMeshComponent* Mesh = GetCharacter()->GetMesh();
	return static_cast<float>(Mesh->GetSocketTransform(Bone, RTS_Component).GetLocation().Z * Mesh->GetComponentScale().Z);
}

bool UBFBossDeathFallComponent::IsPoseInTheAir() const
{
	const UBFBossLocomotionSettings* Settings = GetSettings();
	TArray<float, TInlineAllocator<4>> FootHeights;
	Algo::Transform(Settings->FootBones, FootHeights, [this](FName Bone) { return GetPoseHeight(Bone); });
	return BFBossDeathFallRules::IsInTheAir(FootHeights, Settings->AirborneFootHeight);
}

void UBFBossDeathFallComponent::SetLift(float Lift) const
{
	const ACharacter* Character = GetCharacter();
	USkeletalMeshComponent* Mesh = Character->GetMesh();
	FVector Location = Mesh->GetRelativeLocation();
	Location.Z = Character->GetBaseTranslationOffset().Z + Lift;
	Mesh->SetRelativeLocation(Location);
}

void UBFBossDeathFallComponent::BeginFall()
{
	const ACharacter* Character = GetCharacter();
	const UBFBossLocomotionSettings* Settings = GetSettings();
	if (bFalling || !Character || !Settings || !IsPoseInTheAir())
	{
		return;
	}
	bFalling = true;
	FallSeconds = 0.f;
	UpSpeed = BFBossDeathFallRules::GetStartUpSpeed(UpSpeed, Settings->DeathFallMaxRiseSpeed);
	GlideVelocity = Character->GetVelocity().GetClampedToMaxSize2D(Settings->DeathFallMaxGlideSpeed);
	GlideVelocity.Z = 0.f;
	UE_LOG(LogBossFight, Log, TEXT("BFBossDeathFall begin height=%.1f up_speed=%.1f glide=%.1f frame=%llu"), BodyHeight, UpSpeed, GlideVelocity.Size2D(), GFrameCounter);
}

void UBFBossDeathFallComponent::ResetForRetry()
{
	bFalling = false;
	if (GetCharacter())
	{
		SetLift(0.f);
	}
}

void UBFBossDeathFallComponent::Glide(float DeltaTime)
{
	ACharacter* Character = GetCharacter();
	GlideVelocity = FMath::VInterpConstantTo(GlideVelocity, FVector::ZeroVector, DeltaTime, GetSettings()->DeathFallGlideDeceleration);
	if (!GlideVelocity.IsNearlyZero())
	{
		FHitResult Hit;
		Character->GetCharacterMovement()->SafeMoveUpdatedComponent(GlideVelocity * DeltaTime, Character->GetActorQuat(), true, Hit);
	}
}

void UBFBossDeathFallComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const UBFBossLocomotionSettings* Settings = GetSettings();
	if (!Settings || !GetCharacter() || DeltaTime <= 0.f)
	{
		return;
	}
	const float PoseHeight = GetPoseHeight(Settings->BodyBone);
	if (!bFalling)
	{
		UpSpeed = (PoseHeight - BodyHeight) / DeltaTime;
		BodyHeight = PoseHeight;
		return;
	}
	FallSeconds += DeltaTime;
	Glide(DeltaTime);
	const FBFBossDeathFallStep Step = BFBossDeathFallRules::Advance(BodyHeight, UpSpeed, GetWorld()->GetGravityZ() * Settings->DeathFallGravityScale, PoseHeight, DeltaTime);
	BodyHeight = Step.Height;
	UpSpeed = Step.UpSpeed;
	SetLift(Step.Lift);
	if (BFBossDeathFallRules::HasLanded(Step.Lift, IsPoseInTheAir()))
	{
		bFalling = false;
		UE_LOG(LogBossFight, Log, TEXT("BFBossDeathFall landed seconds=%.3f speed=%.1f frame=%llu"), FallSeconds, UpSpeed, GFrameCounter);
	}
}
