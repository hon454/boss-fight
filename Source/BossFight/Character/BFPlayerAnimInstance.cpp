#include "Character/BFPlayerAnimInstance.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Character/BFPlayerCharacter.h"
#include "Character/BFPlayerMovementRules.h"
#include "Character/BFPlayerMovementSettings.h"
#include "GameFramework/Pawn.h"

UBFPlayerAnimInstance::UBFPlayerAnimInstance()
{
	RootMotionMode = ERootMotionMode::RootMotionFromMontagesOnly;
}

void UBFPlayerAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const APawn* Pawn = TryGetPawnOwner();
	if (!Pawn)
	{
		return;
	}

	const FVector Velocity = Pawn->GetVelocity();
	const FVector Forward = Pawn->GetActorForwardVector();
	const FVector Right = Pawn->GetActorRightVector();
	GroundSpeed = Velocity.Size2D();
	Direction = GroundSpeed > UE_KINDA_SMALL_NUMBER
		? FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(Velocity, Right), FVector::DotProduct(Velocity, Forward)))
		: 0.f;

	const UAbilitySystemComponent* ASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn);
	bIsLockedOn = ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_LockOn);
	bIsSprinting = ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_Sprint);
	const bool bIsDodging = ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_Dodge);
	bIsStrafing = bIsLockedOn && !bIsSprinting && !bIsDodging;

	UpdateLockOnStrafeClip(Pawn);
}

void UBFPlayerAnimInstance::UpdateLockOnStrafeClip(const APawn* Pawn)
{
	const ABFPlayerCharacter* Player = Cast<ABFPlayerCharacter>(Pawn);
	const UBFPlayerMovementSettings* Settings = Player ? Player->MovementSettings.Get() : nullptr;
	if (!Settings)
	{
		LockOnClipDirection = Direction;
		OrientationWarpAngle = 0.f;
		return;
	}

	LockOnClipDirection = BFPlayerMovementRules::SelectLockOnStrafeClipDirection(Direction, LockOnClipDirection,
		Settings->LockOnStrafeSideClipAngle, Settings->LockOnStrafeBackClipAngle, Settings->LockOnStrafeClipHysteresis);
	OrientationWarpAngle = BFPlayerMovementRules::GetOrientationWarpAngle(Direction, LockOnClipDirection);
}
