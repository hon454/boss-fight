#include "Boss/BFBossBodyPushOutComponent.h"

#include "Boss/BFBossAnimInstance.h"
#include "Boss/BFBossBodyPushOutSettings.h"
#include "Boss/BFBossCombatComponent.h"
#include "BossFight.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"

UBFBossBodyPushOutComponent::UBFBossBodyPushOutComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UBFBossBodyPushOutComponent::BeginPlay()
{
	Super::BeginPlay();

	USkeletalMeshComponent* Mesh = GetBossMesh();
	if (!Mesh || !Settings)
	{
		UE_CLOG(Mesh && Mesh->GetPhysicsAsset(), LogBossFight, Error, TEXT("BFBossBodyPushOut on %s has bodies but no settings"), *GetNameSafe(GetOwner()));
		SetComponentTickEnabled(false);
		return;
	}
	AddTickPrerequisiteComponent(Mesh);
	FCollisionResponseContainer PassThrough = Mesh->GetCollisionResponseToChannels();
	PassThrough.SetResponse(ECC_Pawn, ECR_Ignore);
	for (const FName Bone : Settings->PassThroughBones)
	{
		if (FBodyInstance* Body = Mesh->GetBodyInstance(Bone))
		{
			// A skeletal mesh overrides the responses of its bodies, but not those of their shapes.
			const int32 ShapeCount = Body->GetBodySetup()->AggGeom.GetElementCount();
			for (int32 Shape = 0; Shape < ShapeCount; ++Shape)
			{
				Body->SetShapeResponseToChannels(Shape, PassThrough);
			}
		}
		else
		{
			UE_LOG(LogBossFight, Warning, TEXT("BFBossBodyPushOut pass-through bone %s has no body"), *Bone.ToString());
		}
	}
}

void UBFBossBodyPushOutComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Follow(nullptr);
	Super::EndPlay(EndPlayReason);
}

USkeletalMeshComponent* UBFBossBodyPushOutComponent::GetBossMesh() const
{
	const ACharacter* Boss = Cast<ACharacter>(GetOwner());
	return Boss ? Boss->GetMesh() : nullptr;
}

bool UBFBossBodyPushOutComponent::IsBossAttacking() const
{
	const UBFBossCombatComponent* Combat = GetOwner()->FindComponentByClass<UBFBossCombatComponent>();
	return Combat && Combat->IsAttacking();
}

void UBFBossBodyPushOutComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	ACharacter* Player = Cast<ACharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (Player != Followed.Get())
	{
		Follow(Player);
	}
	if (Player)
	{
		// Hit stop slows the boss's own clock; the player must still get out at the set speed.
		PushOut(*Player, GetWorld()->GetDeltaSeconds());
	}
}

void UBFBossBodyPushOutComponent::Follow(ACharacter* Character)
{
	if (ACharacter* Previous = Followed.Get())
	{
		SetMovesThroughBoss(*Previous, false);
		Previous->GetCharacterMovement()->RemoveTickPrerequisiteComponent(this);
	}
	bMovesThroughBoss = false;
	ForgetMotion();
	Followed = Character;
	if (Character)
	{
		Character->GetCharacterMovement()->AddTickPrerequisiteComponent(this);
	}
}

void UBFBossBodyPushOutComponent::GetBlockingBodies(TArray<FBFPushBody>& OutBodies, EBFFlinchBodies Flinch) const
{
	OutBodies.Reset();
	const USkeletalMeshComponent* Mesh = GetBossMesh();
	const UPhysicsAsset* Asset = Mesh ? Mesh->GetPhysicsAsset() : nullptr;
	if (!Asset)
	{
		return;
	}
	const UBFBossAnimInstance* AnimInstance = Flinch == EBFFlinchBodies::Without ? Cast<UBFBossAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
	for (const USkeletalBodySetup* Setup : Asset->SkeletalBodySetups)
	{
		if (!Setup || (Settings && Settings->PassThroughBones.Contains(Setup->BoneName)))
		{
			continue;
		}
		const FTransform Shown = Mesh->GetSocketTransform(Setup->BoneName);
		const FTransform Bone = AnimInstance ? Shown * AnimInstance->GetFlinchRemoval(Setup->BoneName) : Shown;
		const float Scale = Bone.GetMinimumAxisScale();
		for (const FKSphylElem& Capsule : Setup->AggGeom.SphylElems)
		{
			const FTransform Shape = Capsule.GetTransform();
			const FVector Half = Shape.GetUnitAxis(EAxis::Z) * Capsule.Length * 0.5f;
			OutBodies.Add({ Bone.TransformPosition(Shape.GetLocation() - Half), Bone.TransformPosition(Shape.GetLocation() + Half), Capsule.Radius * Scale, Setup->BoneName });
		}
	}
}

float UBFBossBodyPushOutComponent::PushOut(ACharacter& Character, float DeltaSeconds)
{
	const UCapsuleComponent* Capsule = Character.GetCapsuleComponent();
	if (!Settings || Capsule->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block || !Capsule->IsQueryCollisionEnabled())
	{
		SetMovesThroughBoss(Character, false);
		ForgetMotion();
		return 0.f;
	}

	TArray<FBFPushBody> Bodies;
	GetBlockingBodies(Bodies);
	const auto Shape = [Capsule]() { return FBFPushCapsule{ Capsule->GetComponentLocation(), Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight_WithoutHemisphere() }; };
	const FVector Start = Capsule->GetComponentLocation();
	const FVector Push = ChoosePush(Bodies, Shape(), DeltaSeconds);
	if (!Push.IsNearlyZero())
	{
		MoveAgainstWorld(Character, BFBossBodyPushOutRules::LimitPush(Push, Settings->bLimitPushSpeed ? Settings->MaxPushSpeed : 0.f, DeltaSeconds));
	}

	// The engine's own depenetration lifts the player onto the body, so movement ignores the boss until the push has finished and
	// while a flinching part passes over the player.
	const FBFPushCapsule Moved = Shape();
	const auto Overlaps = [&Moved](const FBFPushBody& Body) { return BFBossBodyPushOutRules::PenetrationDepth(Body, Moved) > 0.f; };
	bool bOverlaps = Bodies.ContainsByPredicate(Overlaps);
	const USkeletalMeshComponent* Mesh = GetBossMesh();
	const UBFBossAnimInstance* AnimInstance = Mesh ? Cast<UBFBossAnimInstance>(Mesh->GetAnimInstance()) : nullptr;
	if (!bOverlaps && AnimInstance && AnimInstance->IsHitReacting())
	{
		GetBlockingBodies(Bodies, EBFFlinchBodies::With);
		bOverlaps = Bodies.ContainsByPredicate(Overlaps);
	}
	SetMovesThroughBoss(Character, bOverlaps);
	return FVector::Dist(Start, Capsule->GetComponentLocation());
}

FVector UBFBossBodyPushOutComponent::ChoosePush(TArray<FBFPushBody>& Bodies, const FBFPushCapsule& Capsule, float DeltaSeconds)
{
	if (Settings->PushDirection == EBFBodyPushDirection::AwayFromBody)
	{
		ForgetMotion();
		return BFBossBodyPushOutRules::ResolvePush(Bodies, Capsule, Settings->Separation, Settings->MaxIterations);
	}

	if (PreviousBodies.Num() == Bodies.Num())
	{
		for (int32 Index = 0; Index < Bodies.Num(); ++Index)
		{
			Bodies[Index].StartMotion = Bodies[Index].Start - PreviousBodies[Index].Start;
			Bodies[Index].EndMotion = Bodies[Index].End - PreviousBodies[Index].End;
		}
	}
	PreviousBodies = Bodies;

	SecondsSinceContact += DeltaSeconds;
	if (SecondsSinceContact > Settings->ContactMemory)
	{
		HeldExit = EBFPushExit::None;
	}

	const float LookAheadSeconds = Settings->bNoEarlyPushInAttacks && IsBossAttacking() ? 0.f : Settings->EarlyLookAheadSeconds;
	const FBFPushEarlyParams EarlyParams{ LookAheadSeconds, Settings->EarlyStrength, Settings->EarlyMaxSpeed, Settings->MinMotionSpeed, Settings->EarlyMaxDistance, Settings->Separation };
	const FVector Wanted = BFBossBodyPushOutRules::EarlyPushVelocity(Bodies, Capsule, EarlyParams, DeltaSeconds, HeldExit);
	EarlyVelocity = FMath::VInterpConstantTo(EarlyVelocity, Wanted, DeltaSeconds, Settings->EarlyAcceleration);
	const FVector EarlyPush = EarlyVelocity * DeltaSeconds;
	FBFPushCapsule Moved = Capsule;
	Moved.Center += EarlyPush;

	const FBFPushAroundParams Params{ Settings->Separation, Settings->MaxIterations, Settings->MinMotionSpeed * DeltaSeconds, Settings->MaxDetour };
	const FVector Push = EarlyPush + BFBossBodyPushOutRules::ResolvePushAroundMotion(Bodies, Moved, Params, HeldExit);
	if (HeldExit == EBFPushExit::Behind)
	{
		EarlyVelocity = FVector::ZeroVector;
	}
	if (!Push.IsNearlyZero())
	{
		SecondsSinceContact = 0.f;
	}
	return Push;
}

void UBFBossBodyPushOutComponent::ForgetMotion()
{
	PreviousBodies.Reset();
	EarlyVelocity = FVector::ZeroVector;
	HeldExit = EBFPushExit::None;
	SecondsSinceContact = 0.f;
}

void UBFBossBodyPushOutComponent::MoveAgainstWorld(ACharacter& Character, const FVector& Push) const
{
	UCapsuleComponent* Capsule = Character.GetCapsuleComponent();
	const bool bIgnoredBoss = Capsule->GetMoveIgnoreActors().Contains(GetOwner());
	Capsule->IgnoreActorWhenMoving(GetOwner(), true);
	FHitResult Hit;
	Capsule->MoveComponent(Push, Capsule->GetComponentQuat(), true, &Hit);
	if (Hit.IsValidBlockingHit())
	{
		const FVector Along = FVector::VectorPlaneProject(Push * (1.f - Hit.Time), Hit.ImpactNormal.GetSafeNormal2D());
		Capsule->MoveComponent(FVector(Along.X, Along.Y, 0.f), Capsule->GetComponentQuat(), true);
	}
	Capsule->IgnoreActorWhenMoving(GetOwner(), bIgnoredBoss);
}

void UBFBossBodyPushOutComponent::SetMovesThroughBoss(ACharacter& Character, bool bMovesThrough)
{
	if (bMovesThroughBoss != bMovesThrough)
	{
		bMovesThroughBoss = bMovesThrough;
		Character.GetCapsuleComponent()->IgnoreActorWhenMoving(GetOwner(), bMovesThrough);
	}
}
