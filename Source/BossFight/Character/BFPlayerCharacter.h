#pragma once

#include "ActiveGameplayEffectHandle.h"
#include "Character/BFCharacterBase.h"
#include "Character/BFLocomotionGait.h"
#include "Input/BFPressDurationClassifier.h"
#include "BFPlayerCharacter.generated.h"

class UBFCameraRequestComponent;
class USkeletalMeshComponent;
class UBFLockOnComponent;
class UBFCombatAttributeSet;
class UBFPlayerAttributeSet;
class UBFPlayerMovementSettings;
class UBFInputConfig;
class UInputMappingContext;
struct FInputActionValue;
struct FOnAttributeChangeData;

UCLASS()
class BOSSFIGHT_API ABFPlayerCharacter : public ABFCharacterBase
{
	GENERATED_BODY()

public:
	ABFPlayerCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual void NotifyControllerChanged() override;
	virtual void Tick(float DeltaSeconds) override;

	FVector2D GetMoveInput() const { return MoveInput; }
	EBFLocomotionGait GetLocomotionGait() const { return LocomotionGait; }
	FVector GetMoveInputWorldDirection() const;
	void TurnDuringDodge(float Yaw);
	UBFCameraRequestComponent* GetCameraRequest() const { return CameraRequest; }
	UBFLockOnComponent* GetLockOn() const { return LockOn; }
	USkeletalMeshComponent* GetWeaponMesh() const { return WeaponMesh; }
	USkeletalMeshComponent* GetShieldMesh() const { return ShieldMesh; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<const UBFInputConfig> InputConfig;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	TObjectPtr<const UBFPlayerMovementSettings> MovementSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina")
	TSubclassOf<UGameplayEffect> StaminaRegenDelayEffect;

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	void InputTagPressed(FGameplayTag InputTag);
	void InputTagReleased(FGameplayTag InputTag);
	void Move(const FInputActionValue& Value);
	void StopMove(const FInputActionValue& Value);
	void LookStick(const FInputActionValue& Value);
	void LookMouse(const FInputActionValue& Value);
	void ToggleLockOn(const FInputActionValue& Value);
	void PressWalk(const FInputActionValue& Value);
	void ReleaseWalk(const FInputActionValue& Value);

	void UpdateSprintRequest();
	void UpdateMovementMode();
	void UpdateDodgeTurn(float DeltaSeconds);
	void UpdateBraking();
	void LatchStopBraking(float Speed);
	void SetSprintInputHeld(bool bHeld);
	bool HasStateTag(const FGameplayTag& Tag) const;
	float GetStamina() const;
	void OnStaminaChanged(const FOnAttributeChangeData& Change);
	void RestartStaminaRegenDelay();

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UBFCameraRequestComponent> CameraRequest;

	UPROPERTY(VisibleAnywhere, Category = "Lock-On")
	TObjectPtr<UBFLockOnComponent> LockOn;

	UPROPERTY(VisibleAnywhere, Category = "Equipment")
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	UPROPERTY(VisibleAnywhere, Category = "Equipment")
	TObjectPtr<USkeletalMeshComponent> ShieldMesh;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UBFCombatAttributeSet> CombatAttributes;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UBFPlayerAttributeSet> PlayerAttributes;

	FActiveGameplayEffectHandle StaminaRegenDelayHandle;
	FBFPressDurationClassifier DodgeButton;
	FVector2D MoveInput = FVector2D::ZeroVector;
	TOptional<float> DodgeTurnYaw;
	EBFLocomotionGait LocomotionGait = EBFLocomotionGait::Run;
	float StopBrakingDeceleration = 0.f;
	float StopBrakingFriction = 0.f;
	bool bWasMovingByInput = false;
	bool bWasStopBraking = false;
	bool bSprintExhausted = false;
	bool bSprintInputHeld = false;
	bool bWalkHeld = false;
};
