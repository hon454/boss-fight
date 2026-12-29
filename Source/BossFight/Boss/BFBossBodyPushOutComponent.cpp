#include "Boss/BFBossBodyPushOutComponent.h"

#include "Boss/BFBossAnimInstance.h"
#include "Boss/BFBossAttackDefinition.h"
#include "Boss/BFBossBodyPushOutSettings.h"
#include "Boss/BFBossCombatComponent.h"
#include "BossFight.h"
#include "Combat/BFHitSweepComponent.h"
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

void UBFBossBodyPushOutComponent::OpenNoPushWindow(const UObject& Source, TConstArrayView<FName> Bones)
{
	const USkeletalMeshComponent* Mesh = GetBossMesh();
	TArray<FBFPushBody> Bodies;
	GetBlockingBodies(Bodies);
	TArray<FName> BodyBones;
	for (const FName Bone : Bones)
	{
		bool bHasBody = false;
		for (const FBFPushBody& Body : Bodies)
		{
			if (Body.BoneName == Bone || Mesh->BoneIsChildOf(Body.BoneName, Bone))
			{
				BodyBones.AddUnique(Body.BoneName);
				bHasBody = true;
			}
		}
		UE_CLOG(!bHasBody, LogBossFight, Warning, TEXT("BFBossBodyPushOut no-push bone %s of %s has no body that pushes, nor has a bone below it"), *Bone.ToString(), *GetPathNameSafe(&Source));
	}
	NoPushWindows.RemoveAll([&Source](const FBFNoPushWindow& Window) { return Window.Source == FObjectKey(&Source); });
	NoPushWindows.Add({ &Source, MoveTemp(BodyBones) });
}

void UBFBossBodyPushOutComponent::CloseNoPushWindow(const UObject& Source)
{
	for (FBFNoPushWindow& Window : NoPushWindows)
	{
		if (Window.Source == FObjectKey(&Source))
		{
			Window.ClosedAtHitWindow = GetHitWindowSerial();
		}
	}
}

int32 UBFBossBodyPushOutComponent::GetHitWindowSerial() const
{
	const UBFHitSweepComponent* HitSweep = GetOwner()->FindComponentByClass<UBFHitSweepComponent>();
	return HitSweep ? HitSweep->GetHitWindowSerial() : 0;
}

void UBFBossBodyPushOutComponent::EndNoPushWindows(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule)
{
	const int32 HitWindowSerial = GetHitWindowSerial();
	NoPushWindows.RemoveAll([&](const FBFNoPushWindow& Window) { return !BFBossBodyPushOutRules::KeepsNoPushWindow(Window, Bodies, Capsule, HitWindowSerial); });
}

float UBFBossBodyPushOutComponent::PushOut(ACharacter& Character, float DeltaSeconds)
{
	const UCapsuleComponent* Capsule = Character.GetCapsuleComponent();
	if (!Settings || Capsule->GetCollisionResponseToChannel(ECC_Pawn) != ECR_Block || !Capsule->IsQueryCollisionEnabled())
	{
		SetMovesThroughBoss(Character, false);
		ForgetMotion();
		NoPushWindows.RemoveAll([](const FBFNoPushWindow& Window) { return Window.ClosedAtHitWindow.IsSet(); });
		return 0.f;
	}

	TArray<FBFPushBody> Bodies;
	GetBlockingBodies(Bodies);
	const auto Shape = [Capsule]() { return FBFPushCapsule{ Capsule->GetComponentLocation(), Capsule->GetScaledCapsuleRadius(), Capsule->GetScaledCapsuleHalfHeight_WithoutHemisphere() }; };
	const FVector Start = Capsule->GetComponentLocation();
	MeasureMotion(Bodies);
	TArray<FBFPushBody> Pushing = Bodies;
	if (!NoPushWindows.IsEmpty())
	{
		EndNoPushWindows(Bodies, Shape());
		const auto IsHeld = [this](const FBFPushBody& Body) { return BFBossBodyPushOutRules::IsInNoPushWindow(Body, NoPushWindows); };
		Pushing.RemoveAll(IsHeld);
		if (bMovesThroughBoss)
		{
			// The movement ignored the boss, so nothing else stops a player who walks further in.
			// The walk belongs to the last frame, so the push speed of this frame does not limit it.
			MoveAgainstWorld(Character, BFBossBodyPushOutRules::TakeBackWalkInto(Bodies.FilterByPredicate(IsHeld), Shape(), Start - PreviousLocation));
		}
		LogHeld(Bodies.FilterByPredicate(IsHeld), Shape());
	}
	const FVector Push = ChoosePush(Pushing, Shape(), DeltaSeconds);
	if (!Push.IsNearlyZero())
	{
		const FBFPushCapsule Before = Shape();
		MoveAgainstWorld(Character, BFBossBodyPushOutRules::LimitPush(Push, Settings->bLimitPushSpeed ? Settings->MaxPushSpeed : 0.f, DeltaSeconds));
		LogPush(Pushing, Before, Capsule->GetComponentLocation() - Before.Center, DeltaSeconds);
	}

	// The engine's own depenetration lifts the player onto the body, so movement ignores the boss until the push has finished and
	// while a part that does not push, or that flinches, passes over the player.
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
	PreviousLocation = Capsule->GetComponentLocation();
	return FVector::Dist(Start, Capsule->GetComponentLocation());
}

void UBFBossBodyPushOutComponent::MeasureMotion(TArray<FBFPushBody>& Bodies)
{
	if (PreviousBodies.Num() == Bodies.Num())
	{
		for (int32 Index = 0; Index < Bodies.Num(); ++Index)
		{
			Bodies[Index].StartMotion = Bodies[Index].Start - PreviousBodies[Index].Start;
			Bodies[Index].EndMotion = Bodies[Index].End - PreviousBodies[Index].End;
		}
	}
	PreviousBodies = Bodies;
}

FVector UBFBossBodyPushOutComponent::ChoosePush(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, float DeltaSeconds)
{
	if (Settings->PushDirection == EBFBodyPushDirection::AwayFromBody)
	{
		ForgetMotion();
		return BFBossBodyPushOutRules::ResolvePush(Bodies, Capsule, Settings->Separation, Settings->MaxIterations);
	}

	SecondsSinceContact += DeltaSeconds;
	if (SecondsSinceContact > Settings->ContactMemory)
	{
		HeldExit = EBFPushExit::None;
		HeldDirection = FVector::ZeroVector;
	}

	const FBFPushAroundParams Params{ Settings->Separation, Settings->MaxIterations, Settings->MinMotionSpeed * DeltaSeconds, Settings->MaxDetour };
	const FVector Around = BFBossBodyPushOutRules::ResolvePushAroundMotion(Bodies, Capsule, Params, HeldExit);
	const FVector Push = BFBossBodyPushOutRules::KeepPushFromTurningBack(Bodies, Capsule, Params, Around, HeldDirection);
	if (!Push.IsNearlyZero())
	{
		SecondsSinceContact = 0.f;
	}
	return Push;
}

void UBFBossBodyPushOutComponent::LogPush(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule, const FVector& Moved, float DeltaSeconds) const
{
	if (!UE_LOG_ACTIVE(LogBossFight, Log))
	{
		return;
	}
	const FBFPushBody* Pusher = BFBossBodyPushOutRules::FindPushingBody(Bodies, Capsule, Settings->MinMotionSpeed * DeltaSeconds);
	UE_LOG(LogBossFight, Log, TEXT("BFBossBodyPush by=%s moved=%.1f,%.1f %s"), Pusher ? *Pusher->BoneName.ToString() : TEXT("None"), Moved.X, Moved.Y, *DescribeContact(Bodies, Capsule));
}

void UBFBossBodyPushOutComponent::LogHeld(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule) const
{
	if (UE_LOG_ACTIVE(LogBossFight, Log) && Bodies.ContainsByPredicate([&Capsule](const FBFPushBody& Body) { return BFBossBodyPushOutRules::PenetrationDepth(Body, Capsule) > 0.f; }))
	{
		UE_LOG(LogBossFight, Log, TEXT("BFBossBodyPush held %s"), *DescribeContact(Bodies, Capsule));
	}
}

FString UBFBossBodyPushOutComponent::DescribeContact(TConstArrayView<FBFPushBody> Bodies, const FBFPushCapsule& Capsule) const
{
	const UBFBossCombatComponent* Combat = GetOwner()->FindComponentByClass<UBFBossCombatComponent>();
	const UBFBossAttackDefinition* Attack = Combat ? Combat->GetCurrentAttack() : nullptr;
	const UBFBossAnimInstance* AnimInstance = Cast<UBFBossAnimInstance>(GetBossMesh()->GetAnimInstance());
	const float Position = Attack && AnimInstance ? AnimInstance->FindMontagePosition(Attack->Montage).Get(-1.f) : -1.f;
	FString Overlaps;
	for (const FBFPushBody& Body : Bodies)
	{
		const float Depth = BFBossBodyPushOutRules::PenetrationDepth(Body, Capsule);
		if (Depth > 0.f)
		{
			Overlaps += FString::Printf(TEXT("%s%s:%.1f"), Overlaps.IsEmpty() ? TEXT("") : TEXT(","), *Body.BoneName.ToString(), Depth);
		}
	}
	return FString::Printf(TEXT("attack=%s position=%.3f overlaps=%s frame=%llu time=%.4f"), *GetNameSafe(Attack), Position, *Overlaps, GFrameCounter, GetWorld()->GetTimeSeconds());
}

void UBFBossBodyPushOutComponent::ForgetMotion()
{
	PreviousBodies.Reset();
	HeldExit = EBFPushExit::None;
	HeldDirection = FVector::ZeroVector;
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
