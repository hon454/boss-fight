#pragma once

#include "ActiveGameplayEffectHandle.h"
#include "Character/BFCharacterBase.h"
#include "Character/BFLocomotionGait.h"
#include "Character/BFPlayerMovementRules.h"
#include "Input/BFPressDurationClassifier.h"
#include "BFPlayerCharacter.generated.h"

class UBFCameraRequestComponent;
class USkeletalMeshComponent;
class UBFHitSweepComponent;
class UBFSwordTrailComponent;
class UBFWeaponBloodComponent;
class UBFLockOnComponent;
class UBFCombatAttributeSet;
class UBFPlayerAttributeSet;
class UBFPlayerMovementSettings;
class UBFCombatSettings;
class UBFDamageReactionSettings;
class UBFShieldDefinition;
class UBFFlaskDefinition;
class UStaticMeshComponent;
class UBFWeaponDefinition;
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
	virtual bool IsGuardingAgainst(const AActor* Attacker, bool bFromAnySide) const override;
	virtual void HandleGuardedHit(const UBFAttackDefinition& Attack, AActor* Attacker) override;
	virtual void HandleSlashLanded() override;

	FVector2D GetMoveInput() const { return MoveInput; }
	// Sets the move input as the Move action does. Automation tests use it to walk without Enhanced Input.
	void ApplyMoveInput(const FVector2D& Input);
	// Press and release an ability input as the player's button does. Automation tests use them to hold a button without Enhanced Input.
	void InputTagPressed(FGameplayTag InputTag);
	void InputTagReleased(FGameplayTag InputTag);
	EBFLocomotionGait GetLocomotionGait() const { return LocomotionGait; }
	FVector GetMoveInputWorldDirection() const;
	void TurnDuringDodge(float Yaw);
	const FBFTurnInPlace& GetTurnInPlace() const { return TurnInPlace; }
	// Turns the body to where it would face had it kept turning to the lock-on point. A dodge starts from there.
	void CatchUpLockOnFacing();
	// For a turn of the body that does not come from the lock-on.
	void ForgetLockOnFacingLag() { LockOnFacingLag = 0.f; }
	void GrantWeaponAbilities();
	UBFCameraRequestComponent* GetCameraRequest() const { return CameraRequest; }
	UBFLockOnComponent* GetLockOn() const { return LockOn; }
	USkeletalMeshComponent* GetWeaponMesh() const { return WeaponMesh; }
	USkeletalMeshComponent* GetShieldMesh() const { return ShieldMesh; }
	UStaticMeshComponent* GetFlaskMesh() const { return FlaskMesh; }
	// Puts the full or the empty materials of FlaskDefinition on the bottle. Only the full bottle is used for now.
	void SetFlaskFilled(bool bFilled);
	bool IsFlaskFilled() const { return bFlaskFilled; }
	void Respawn();
	// Copy the values of the settings into the parts that keep their own. BeginPlay calls them, and so does whoever changes the settings
	// in play. A new weapon shape drops the sweep in progress.
	void ApplyCombatSettings();
	void ApplyWeaponDefinition();
	void ApplyShieldDefinition();
	// Lets go of every button and stick, as if the player had, without what a release would start: the guard drops, the sprint and the walk
	// end, and a buffered input is dropped. The ability that runs goes on to its end.
	void LetGoOfInput();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<const UBFInputConfig> InputConfig;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Movement")
	TObjectPtr<const UBFPlayerMovementSettings> MovementSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<const UBFCombatSettings> CombatSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<const UBFWeaponDefinition> WeaponDefinition;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<const UBFDamageReactionSettings> DamageReactionSettings;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<const UBFShieldDefinition> ShieldDefinition;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	TObjectPtr<const UBFFlaskDefinition> FlaskDefinition;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina")
	TSubclassOf<UGameplayEffect> GuardCostEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina")
	TSubclassOf<UGameplayEffect> StaminaRegenDelayEffect;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stamina", meta = (Categories = "State"))
	FGameplayTagContainer StaminaRegenHoldTags;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void HandleDamaged(const FGameplayEffectContextHandle& Context, float Damage) override;

private:
	// Executes a hit sound cue for an attack. A hit with no attack definition plays none.
	void ExecuteHitSoundCue(const FGameplayTag& CueTag, const UBFAttackDefinition* Attack, AActor* Attacker);
	// Executes the hit sound cue of the attack's hit grade for an unguarded hit.
	void ExecuteHitSoundCue(const FGameplayEffectContextHandle& Context);
	void OnDeadTagChanged(const FGameplayTag Tag, int32 NewCount);
	void OnWeaponHiddenTagChanged(const FGameplayTag Tag, int32 NewCount);
	void OnFlaskVisibleTagChanged(const FGameplayTag Tag, int32 NewCount);
	void InitializeFlaskMesh();
	bool IsActing() const;
	FTransform FindRespawnTransform() const;

	void Move(const FInputActionValue& Value);
	void StopMove(const FInputActionValue& Value);
	void LookStick(const FInputActionValue& Value);
	void StopLookStick(const FInputActionValue& Value);
	void LookMouse(const FInputActionValue& Value);
	void ToggleLockOn(const FInputActionValue& Value);
	void PressWalk(const FInputActionValue& Value);
	void ReleaseWalk(const FInputActionValue& Value);

	void UpdateSprintRequest();
	void UpdateGuardRequest();
	void SpendGuardStamina(float Cost, float Floor);
	void UpdateMovementMode();
	void UpdateLockOnFacing(float DeltaSeconds);
	void UpdateDodgeTurn(float DeltaSeconds);
	void UpdateAttackTurn(float DeltaSeconds);
	void UpdateMoveCancel();
	bool IsFlaskPressQueued() const;
	void UpdateBraking();
	void LatchStopBraking(float Speed);
	void SetSprintInputHeld(bool bHeld);
	bool HasStateTag(const FGameplayTag& Tag) const;
	float GetStamina() const;
	void OnStaminaChanged(const FOnAttributeChangeData& Change);
	void RestartStaminaRegenDelay();
	void OnStaminaRegenHoldTagChanged(const FGameplayTag Tag, int32 NewCount);
	void UpdateStaminaRegenHold();

	UPROPERTY(VisibleAnywhere, Category = "Camera")
	TObjectPtr<UBFCameraRequestComponent> CameraRequest;

	UPROPERTY(VisibleAnywhere, Category = "Lock-On")
	TObjectPtr<UBFLockOnComponent> LockOn;

	UPROPERTY(VisibleAnywhere, Category = "Equipment")
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UBFHitSweepComponent> HitSweep;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UBFSwordTrailComponent> SwordTrail;

	UPROPERTY(VisibleAnywhere, Category = "Combat")
	TObjectPtr<UBFWeaponBloodComponent> WeaponBlood;

	UPROPERTY(VisibleAnywhere, Category = "Equipment")
	TObjectPtr<USkeletalMeshComponent> ShieldMesh;

	UPROPERTY(VisibleAnywhere, Category = "Equipment")
	TObjectPtr<UStaticMeshComponent> FlaskMesh;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UBFCombatAttributeSet> CombatAttributes;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UBFPlayerAttributeSet> PlayerAttributes;

	FActiveGameplayEffectHandle StaminaRegenDelayHandle;
	FTransform StartTransform;
	FBFPressDurationClassifier DodgeButton;
	FVector2D MoveInput = FVector2D::ZeroVector;
	TOptional<float> DodgeTurnYaw;
	FBFTurnInPlace TurnInPlace;
	FBFSprintStopHold SprintStopHold;
	// In degrees, from the body to where it would face had it kept turning to the lock-on point.
	float LockOnFacingLag = 0.f;
	TArray<FGameplayAbilitySpecHandle> WeaponAbilityHandles;
	EBFLocomotionGait LocomotionGait = EBFLocomotionGait::Run;
	float StopBrakingDeceleration = 0.f;
	float StopBrakingFriction = 0.f;
	bool bWasMovingByInput = false;
	bool bFlaskFilled = true;
	bool bWasStopBraking = false;
	bool bFacingLockOnTarget = false;
	bool bSprintExhausted = false;
	bool bSprintInputHeld = false;
	bool bWalkHeld = false;
	bool bGuardHeld = false;
	bool bStaminaRegenHeld = false;
};
