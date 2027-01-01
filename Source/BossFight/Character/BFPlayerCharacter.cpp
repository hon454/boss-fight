#include "Character/BFPlayerCharacter.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFFlaskRules.h"
#include "Camera/BFCameraRequestComponent.h"
#include "Camera/BFCameraSettings.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "AbilitySystem/BFPlayerAttributeSet.h"
#include "AbilitySystem/BFStaminaRules.h"
#include "Animation/AnimInstance.h"
#include "BossFight.h"
#include "Character/BFDamageReactionSettings.h"
#include "Character/BFFlaskDefinition.h"
#include "Character/BFPlayerMovementRules.h"
#include "Combat/BFCollisionChannels.h"
#include "GameFramework/GameModeBase.h"
#include "TimerManager.h"
#include "Character/BFPlayerMovementSettings.h"
#include "Combat/BFAttackRules.h"
#include "Combat/BFCombatSettings.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFGuardRules.h"
#include "Combat/BFHitReactionRules.h"
#include "Combat/BFShieldDefinition.h"
#include "Combat/BFHitSweepComponent.h"
#include "Combat/BFSwordTrailComponent.h"
#include "Combat/BFLockOnComponent.h"
#include "Combat/BFWeaponBloodComponent.h"
#include "Combat/BFWeaponDefinition.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/CollisionProfile.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameplayEffect.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/PlayerController.h"
#include "Input/BFInputBinding.h"
#include "Input/BFInputBufferRules.h"
#include "InputActionValue.h"

namespace
{
	const FName WeaponSocketName(TEXT("weapon_r"));
	const FName ShieldSocketName(TEXT("shield_l"));

#if !UE_BUILD_SHIPPING
	TAutoConsoleVariable<bool> CVarStepTurn(TEXT("bf.LockOn.StepTurn"), true,
		TEXT("1 turns a standing locked-on body with a step once it is TurnInPlaceAngle off the lock-on point. 0 turns it with the point all the time, as before Q-180."));
#endif

	bool IsStepTurnOn()
	{
#if UE_BUILD_SHIPPING
		return true;
#else
		return CVarStepTurn.GetValueOnGameThread();
#endif
	}

	USkeletalMeshComponent* CreateEquipmentMesh(ACharacter& Owner, FName ComponentName, FName SocketName)
	{
		USkeletalMeshComponent* EquipmentMesh = Owner.CreateDefaultSubobject<USkeletalMeshComponent>(ComponentName);
		EquipmentMesh->SetupAttachment(Owner.GetMesh(), SocketName);
		EquipmentMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		EquipmentMesh->SetGenerateOverlapEvents(false);
		EquipmentMesh->SetCanEverAffectNavigation(false);
		return EquipmentMesh;
	}
}

ABFPlayerCharacter::ABFPlayerCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	CombatAttributes = CreateDefaultSubobject<UBFCombatAttributeSet>(TEXT("CombatAttributes"));
	PlayerAttributes = CreateDefaultSubobject<UBFPlayerAttributeSet>(TEXT("PlayerAttributes"));
	CameraRequest = CreateDefaultSubobject<UBFCameraRequestComponent>(TEXT("CameraRequest"));
	LockOn = CreateDefaultSubobject<UBFLockOnComponent>(TEXT("LockOn"));
	HitSweep = CreateDefaultSubobject<UBFHitSweepComponent>(TEXT("HitSweep"));
	SwordTrail = CreateDefaultSubobject<UBFSwordTrailComponent>(TEXT("SwordTrail"));
	SwordTrail->SetupAttachment(GetRootComponent());
	WeaponBlood = CreateDefaultSubobject<UBFWeaponBloodComponent>(TEXT("WeaponBlood"));
	WeaponMesh = CreateEquipmentMesh(*this, TEXT("WeaponMesh"), WeaponSocketName);
	ShieldMesh = CreateEquipmentMesh(*this, TEXT("ShieldMesh"), ShieldSocketName);
	// FlaskDefinition names the socket, so BeginPlay attaches the bottle to it. Hidden until State.FlaskVisible opens.
	FlaskMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlaskMesh"));
	FlaskMesh->SetupAttachment(GetMesh());
	FlaskMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	FlaskMesh->SetGenerateOverlapEvents(false);
	FlaskMesh->SetCanEverAffectNavigation(false);
	FlaskMesh->SetVisibility(false);

	// The channels of Maps/Arena: the world, the floor's sun and the characters' own lights.
	for (UPrimitiveComponent* Visible : { static_cast<UPrimitiveComponent*>(GetMesh()), static_cast<UPrimitiveComponent*>(WeaponMesh), static_cast<UPrimitiveComponent*>(ShieldMesh),
		static_cast<UPrimitiveComponent*>(FlaskMesh) })
	{
		Visible->SetLightingChannels(true, true, true);
		Visible->SetReceivesDecals(false);
	}

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;

	StaminaRegenHoldTags.AddTag(BFGameplayTags::State_Attack);
	StaminaRegenHoldTags.AddTag(BFGameplayTags::State_Dodge);
	StaminaRegenHoldTags.AddTag(BFGameplayTags::State_GuardHit);

	GetMesh()->SetCollisionResponseToChannel(BFCollisionChannels::HitDetection, ECR_Overlap);
	GetCapsuleComponent()->SetCollisionResponseToChannel(BFCollisionChannels::PlayerBounds, ECR_Block);
}

void ABFPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	// UBFPlayerAnimInstance poses a turn in place one tick ahead, for the yaw that this Tick sets after it.
	AddTickPrerequisiteComponent(GetMesh());

	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	ASC->FlushInputBufferBefore(GetCharacterMovement()->PrimaryComponentTick);
	ASC->FlushInputBufferBefore(GetMesh()->PrimaryComponentTick);
	ASC->GetGameplayAttributeValueChangeDelegate(UBFPlayerAttributeSet::GetStaminaAttribute()).AddUObject(this, &ThisClass::OnStaminaChanged);
	for (const FGameplayTag& Tag : StaminaRegenHoldTags)
	{
		ASC->RegisterGameplayTagEvent(Tag, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &ThisClass::OnStaminaRegenHoldTagChanged);
	}
	UpdateStaminaRegenHold();
	ASC->RegisterGameplayTagEvent(BFGameplayTags::State_Dead, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &ThisClass::OnDeadTagChanged);
	ASC->RegisterGameplayTagEvent(BFGameplayTags::State_WeaponHidden, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &ThisClass::OnWeaponHiddenTagChanged);
	ASC->RegisterGameplayTagEvent(BFGameplayTags::State_FlaskVisible, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &ThisClass::OnFlaskVisibleTagChanged);
	InitializeFlaskMesh();
	StartTransform = GetActorTransform();
	ApplyCombatSettings();
	ApplyWeaponDefinition();
	ApplyShieldDefinition();
	GrantWeaponAbilities();
}

void ABFPlayerCharacter::ApplyCombatSettings()
{
	if (CombatSettings)
	{
		GetBFAbilitySystemComponent()->SetInputBufferSeconds(CombatSettings->InputBufferSeconds);
		GetBFAbilitySystemComponent()->SetStaminaCostWaivedByDefault(CombatSettings->bWaiveStaminaCost);
		HitSweep->SetSubdivision(CombatSettings->SweepSubdivisionDistance, CombatSettings->MaxSweepSubdivisions);
	}
}

void ABFPlayerCharacter::ApplyWeaponDefinition()
{
	if (WeaponDefinition)
	{
		HitSweep->SetWeapon(WeaponMesh, WeaponDefinition->SweepShape);
		SwordTrail->SetWeapon(WeaponMesh, WeaponDefinition->SweepShape, WeaponDefinition->Trail);
		WeaponBlood->SetWeapon(WeaponMesh, WeaponDefinition->Blood);
	}
}

void ABFPlayerCharacter::HandleSlashLanded()
{
	WeaponBlood->Bloody();
}

void ABFPlayerCharacter::ApplyShieldDefinition()
{
	if (ShieldDefinition)
	{
		UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
		ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetGuardedDamageNegationPhysicalAttribute(), ShieldDefinition->GuardedDamageNegationPhysical);
		ASC->SetNumericAttributeBase(UBFCombatAttributeSet::GetGuardedDamageNegationFireAttribute(), ShieldDefinition->GuardedDamageNegationFire);
	}
}

void ABFPlayerCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);
}

void ABFPlayerCharacter::GrantWeaponAbilities()
{
	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	for (const FGameplayAbilitySpecHandle& Handle : WeaponAbilityHandles)
	{
		ASC->ClearAbility(Handle);
	}
	WeaponAbilityHandles.Reset();

	if (!WeaponDefinition)
	{
		return;
	}
	for (const FBFAbilityGrant& Grant : WeaponDefinition->Abilities)
	{
		const FGameplayAbilitySpecHandle Handle = ASC->GrantAbility(Grant, WeaponDefinition);
		if (Handle.IsValid())
		{
			WeaponAbilityHandles.Add(Handle);
		}
	}
}

void ABFPlayerCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	APlayerController* PlayerController = Cast<APlayerController>(Controller);
	if (!PlayerController || !PlayerController->IsLocalController())
	{
		return;
	}

	CameraRequest->ActivateForPlayer(PlayerController);
	if (!DefaultMappingContext)
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(DefaultMappingContext, 0);
	}
}

void ABFPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* EnhancedInput = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EnhancedInput || !InputConfig)
	{
		return;
	}

	BFInputBinding::BindAbilityInputTags(*EnhancedInput, *InputConfig, this, &ThisClass::InputTagPressed, &ThisClass::InputTagReleased);

	if (const UInputAction* MoveAction = InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_Move))
	{
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
		EnhancedInput->BindAction(MoveAction, ETriggerEvent::Completed, this, &ThisClass::StopMove);
	}
	if (const UInputAction* LookStickAction = InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_Look_Stick))
	{
		EnhancedInput->BindAction(LookStickAction, ETriggerEvent::Triggered, this, &ThisClass::LookStick);
		EnhancedInput->BindAction(LookStickAction, ETriggerEvent::Completed, this, &ThisClass::StopLookStick);
	}
	if (const UInputAction* LookMouseAction = InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_Look_Mouse))
	{
		EnhancedInput->BindAction(LookMouseAction, ETriggerEvent::Triggered, this, &ThisClass::LookMouse);
	}
	if (const UInputAction* LockOnAction = InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_LockOn))
	{
		EnhancedInput->BindAction(LockOnAction, ETriggerEvent::Started, this, &ThisClass::ToggleLockOn);
	}
	if (const UInputAction* WalkAction = InputConfig->FindNativeInputAction(BFGameplayTags::InputTag_Walk))
	{
		EnhancedInput->BindAction(WalkAction, ETriggerEvent::Started, this, &ThisClass::PressWalk);
		EnhancedInput->BindAction(WalkAction, ETriggerEvent::Completed, this, &ThisClass::ReleaseWalk);
	}
}

void ABFPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	UpdateGuardRequest();
	UpdateSprintRequest();
	UpdateMovementMode();
	UpdateLockOnFacing(DeltaSeconds);
	UpdateDodgeTurn(DeltaSeconds);
	UpdateMoveCancel();
	UpdateAttackTurn(DeltaSeconds);
}

FVector ABFPlayerCharacter::GetMoveInputWorldDirection() const
{
	if (!BFPlayerMovementRules::HasMoveInput(MoveInput))
	{
		return FVector::ZeroVector;
	}

	const FRotator YawRotation(0.f, GetControlRotation().Yaw, 0.f);
	const FVector Forward = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector Right = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);
	return (Forward * MoveInput.Y + Right * MoveInput.X).GetSafeNormal2D();
}

void ABFPlayerCharacter::TurnDuringDodge(float Yaw)
{
	DodgeTurnYaw = Yaw;
}

void ABFPlayerCharacter::InputTagPressed(FGameplayTag InputTag)
{
	if (InputTag.MatchesTagExact(BFGameplayTags::InputTag_Guard))
	{
		bGuardHeld = true;
		UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
		if (BFGuardRules::DoesGuardReplaceInput(ASC->GetBufferedInput()))
		{
			ASC->ClearInputBuffer();
		}
	}
	if (InputTag.MatchesTagExact(BFGameplayTags::InputTag_Dodge))
	{
		DodgeButton.Press(GetWorld()->GetRealTimeSeconds());
		return;
	}
	GetBFAbilitySystemComponent()->AbilityInputTagPressed(InputTag);
}

void ABFPlayerCharacter::InputTagReleased(FGameplayTag InputTag)
{
	if (InputTag.MatchesTagExact(BFGameplayTags::InputTag_Guard))
	{
		bGuardHeld = false;
	}
	if (InputTag.MatchesTagExact(BFGameplayTags::InputTag_Dodge))
	{
		const double LongPressSeconds = InputConfig ? InputConfig->DodgeLongPressSeconds : 0.0;
		if (DodgeButton.Release(GetWorld()->GetRealTimeSeconds(), LongPressSeconds))
		{
			const FGameplayTag DodgeTag = BFPlayerMovementRules::SelectDodgeInputTag(BFPlayerMovementRules::HasMoveInput(MoveInput));
			GetBFAbilitySystemComponent()->AbilityInputTagPressed(DodgeTag);
			GetBFAbilitySystemComponent()->AbilityInputTagReleased(DodgeTag);
		}
		return;
	}
	GetBFAbilitySystemComponent()->AbilityInputTagReleased(InputTag);
}

void ABFPlayerCharacter::Move(const FInputActionValue& Value)
{
	ApplyMoveInput(Value.Get<FVector2D>());
}

void ABFPlayerCharacter::ApplyMoveInput(const FVector2D& Input)
{
	MoveInput = Input;
	if (IsActing())
	{
		return;
	}
	AddMovementInput(GetMoveInputWorldDirection());
}

void ABFPlayerCharacter::StopMove(const FInputActionValue& Value)
{
	MoveInput = FVector2D::ZeroVector;
	UpdateBraking();
}

void ABFPlayerCharacter::PressWalk(const FInputActionValue& Value)
{
	bWalkHeld = true;
}

void ABFPlayerCharacter::ReleaseWalk(const FInputActionValue& Value)
{
	bWalkHeld = false;
}

void ABFPlayerCharacter::LookStick(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	LockOn->AddSwitchStickInput(Axis.X);
	if (LockOn->IsLockedOn())
	{
		return;
	}
	CameraRequest->AddStickLookInput(Axis, GetWorld()->GetDeltaSeconds());
}

void ABFPlayerCharacter::StopLookStick(const FInputActionValue& Value)
{
	LockOn->AddSwitchStickInput(0.f);
}

void ABFPlayerCharacter::LookMouse(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (LockOn->IsLockedOn())
	{
		if (CameraRequest->Settings)
		{
			LockOn->AddSwitchMouseYaw(Axis.X * CameraRequest->Settings->MouseYawDegreesPerUnit);
		}
		return;
	}
	CameraRequest->AddMouseLookInput(Axis);
}

void ABFPlayerCharacter::ToggleLockOn(const FInputActionValue& Value)
{
	if (HasStateTag(BFGameplayTags::State_Dead))
	{
		return;
	}
	LockOn->ToggleLockOn();
}

bool ABFPlayerCharacter::IsActing() const
{
	return HasStateTag(BFGameplayTags::State_Dodge) || HasStateTag(BFGameplayTags::State_Attack) || HasStateTag(BFGameplayTags::State_HitReact) || HasStateTag(BFGameplayTags::State_Dead)
		|| HasStateTag(BFGameplayTags::State_GuardHit) || HasStateTag(BFGameplayTags::State_GuardBreak);
}

void ABFPlayerCharacter::OnDeadTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	if (NewCount > 0)
	{
		LockOn->ClearLockOn();
		SetSprintInputHeld(false);
	}
}

void ABFPlayerCharacter::OnWeaponHiddenTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	WeaponMesh->SetVisibility(NewCount <= 0);
	UE_LOG(LogBossFight, Log, TEXT("BFWeapon visible=%d frame=%llu time=%.4f"), NewCount <= 0 ? 1 : 0, GFrameCounter, GetWorld()->GetTimeSeconds());
}

void ABFPlayerCharacter::OnFlaskVisibleTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	FlaskMesh->SetVisibility(NewCount > 0);
	UE_LOG(LogBossFight, Log, TEXT("BFFlask visible=%d frame=%llu time=%.4f"), NewCount > 0 ? 1 : 0, GFrameCounter, GetWorld()->GetTimeSeconds());
}

void ABFPlayerCharacter::InitializeFlaskMesh()
{
	FlaskMesh->SetVisibility(false);
	if (!FlaskDefinition)
	{
		return;
	}
	FlaskMesh->SetStaticMesh(FlaskDefinition->Mesh);
	FlaskMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, FlaskDefinition->SocketName);
	SetFlaskFilled(true);
}

void ABFPlayerCharacter::SetFlaskFilled(bool bFilled)
{
	bFlaskFilled = bFilled;
	if (!FlaskDefinition)
	{
		return;
	}
	for (const TPair<FName, TObjectPtr<UMaterialInterface>>& Slot : bFilled ? FlaskDefinition->FullMaterials : FlaskDefinition->EmptyMaterials)
	{
		FlaskMesh->SetMaterialByName(Slot.Key, Slot.Value);
	}
}

void ABFPlayerCharacter::Respawn()
{
	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	ASC->CancelAllAbilities();
	ASC->ClearInputBuffer();
	ASC->CloseAllMontageWindows();
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->StopAllMontages(0.f);
	}
	// After the abilities end, since ending one can start the Stamina regen delay. Only the startup effects stay: anything else came
	// on during the run and would carry the dead player's state into the retry.
	const int32 RemovedEffects = ASC->RemoveActiveEffects(FGameplayEffectQuery(FActiveGameplayEffectQueryCustomMatch::CreateLambda([this](const FActiveGameplayEffect& Effect)
	{
		return !Effect.Spec.Def || !StartupEffects.Contains(Effect.Spec.Def->GetClass());
	})));
	StaminaRegenDelayHandle.Invalidate();
	HitSweep->StopHitWindow();
	SwordTrail->ClearTrail();
	WeaponBlood->Clean();
	DodgeButton = FBFPressDurationClassifier();
	bGuardHeld = false;
	ShieldMesh->SetRelativeTransform(FTransform::Identity);
	WeaponMesh->SetVisibility(true);
	FlaskMesh->SetVisibility(false);
	SetSprintInputHeld(false);
	bSprintExhausted = false;
	DodgeTurnYaw.Reset();
	// The death clears the lock-on, but the result menu's retry respawns a living player that may still hold one.
	LockOn->ClearLockOn();
	FillAllVitalsToMax();

	const FTransform RespawnTransform = FindRespawnTransform();
	TeleportTo(RespawnTransform.GetLocation(), RespawnTransform.Rotator(), false, true);
	CameraRequest->CutToPawn();
	// The engine resets the cloth only on a move over TeleportDistanceThreshold. A player who died closer to the entrance stands up in one frame,
	// and the kept cape would whip after the body.
	GetMesh()->ForceClothNextUpdateTeleportAndReset();
	GetCharacterMovement()->StopMovementImmediately();
	if (Controller)
	{
		Controller->SetControlRotation(RespawnTransform.Rotator());
	}

	FGameplayTagContainer OwnedTags;
	ASC->GetOwnedGameplayTags(OwnedTags);
	UE_LOG(LogBossFight, Log, TEXT("BFRespawn done player=%s location=%s hp=%.2f stamina=%.2f tags=%s removed_effects=%d time=%.4f frame=%llu"), *GetName(),
		*GetActorLocation().ToCompactString(), CombatAttributes->GetHP(), GetStamina(), *OwnedTags.ToStringSimple(), RemovedEffects, GetWorld()->GetTimeSeconds(), GFrameCounter);
}

void ABFPlayerCharacter::LetGoOfInput()
{
	if (InputConfig)
	{
		for (const FBFInputTagMapping& Mapping : InputConfig->AbilityInputMappings)
		{
			// Letting go of a short press of the dodge button would roll.
			if (Mapping.InputTag != BFGameplayTags::InputTag_Dodge)
			{
				InputTagReleased(Mapping.InputTag);
			}
		}
	}
	GetBFAbilitySystemComponent()->ClearInputBuffer();
	DodgeButton = FBFPressDurationClassifier();
	SetSprintInputHeld(false);
	bWalkHeld = false;
	MoveInput = FVector2D::ZeroVector;
	UpdateBraking();
	LockOn->AddSwitchStickInput(0.f);
}

FTransform ABFPlayerCharacter::FindRespawnTransform() const
{
	AGameModeBase* GameMode = GetWorld()->GetAuthGameMode();
	const AActor* PlayerStart = GameMode && Controller ? GameMode->FindPlayerStart(Controller) : nullptr;
	if (!PlayerStart)
	{
		return StartTransform;
	}
	FRotator Rotation = PlayerStart->GetActorRotation();
	Rotation.Pitch = 0.f;
	Rotation.Roll = 0.f;
	return FTransform(Rotation, PlayerStart->GetActorLocation());
}

void ABFPlayerCharacter::UpdateSprintRequest()
{
	if (!InputConfig)
	{
		return;
	}

	DodgeButton.Update(GetWorld()->GetRealTimeSeconds(), InputConfig->DodgeLongPressSeconds);
	bSprintExhausted = BFPlayerMovementRules::IsSprintExhausted(bSprintExhausted, DodgeButton.IsPressed(), GetStamina());
	const bool bWantsSprint = BFPlayerMovementRules::ShouldSprint(DodgeButton.IsLongHolding(), BFPlayerMovementRules::HasMoveInput(MoveInput), bSprintExhausted);

	if (!bWantsSprint)
	{
		SetSprintInputHeld(false);
		return;
	}

	if (HasStateTag(BFGameplayTags::State_Guard) || HasStateTag(BFGameplayTags::State_GuardHit) || HasStateTag(BFGameplayTags::State_GuardBreak)
		|| (HasStateTag(BFGameplayTags::State_Recovering) && !HasStateTag(BFGameplayTags::State_CancelWindow_Move)))
	{
		SetSprintInputHeld(false);
		return;
	}

	const bool bHitReactionHoldsSprint = HasStateTag(BFGameplayTags::State_HitReact) && !HasStateTag(BFGameplayTags::State_CancelWindow_Move);
	if (!HasStateTag(BFGameplayTags::State_Sprint) && !HasStateTag(BFGameplayTags::State_Dodge) && !HasStateTag(BFGameplayTags::State_Attack)
		&& !HasStateTag(BFGameplayTags::State_Dead) && !bHitReactionHoldsSprint)
	{
		bSprintInputHeld = true;
		GetBFAbilitySystemComponent()->AbilityInputTagPressed(BFGameplayTags::InputTag_Dodge_Sprint);
	}
}

void ABFPlayerCharacter::UpdateGuardRequest()
{
	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	FGameplayTagContainer OwnedTags;
	ASC->GetOwnedGameplayTags(OwnedTags);
	if (!BFGuardRules::ShouldRaiseHeldGuard(bGuardHeld, OwnedTags, BFGameplayTags::State_Guard, IsFlaskPressQueued()))
	{
		return;
	}
	if (ASC->CanActivateAbilityBoundToInputTag(BFGameplayTags::InputTag_Guard))
	{
		ASC->AbilityInputTagPressed(BFGameplayTags::InputTag_Guard);
	}
}

bool ABFPlayerCharacter::IsGuardingAgainst(const AActor* Attacker, bool bFromAnySide) const
{
	if (!Attacker || !DamageReactionSettings)
	{
		return false;
	}
	FGameplayTagContainer OwnedTags;
	GetBFAbilitySystemComponent()->GetOwnedGameplayTags(OwnedTags);
	const float Angle = BFHitReactionRules::GetHitFromAngle(GetActorLocation(), GetActorRotation().Yaw, Attacker->GetActorLocation());
	return BFGuardRules::IsGuarding(OwnedTags, BFGameplayTags::State_Guard, bFromAnySide ? 0.f : Angle, DamageReactionSettings->GuardHalfAngle);
}

void ABFPlayerCharacter::HandleGuardedHit(const UBFAttackDefinition& Attack, AActor* Attacker)
{
	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	const float StaminaBefore = GetStamina();
	const bool bWaived = ASC->IsStaminaCostWaived();
	const float Floor = BFGuardRules::GetGuardStaminaFloor(ASC->GetNumericAttribute(UBFPlayerAttributeSet::GetMaxStaminaAttribute()),
		DamageReactionSettings ? DamageReactionSettings->GuardStaminaFloorScale : 0.f);
	const FBFGuardStaminaResult Result = BFGuardRules::ResolveGuardStamina(StaminaBefore, Attack.GuardStaminaCost, bWaived, Floor);
	if (!bWaived)
	{
		SpendGuardStamina(Attack.GuardStaminaCost, Floor);
	}
	const FGameplayTag EventTag = Result.Outcome == EBFGuardOutcome::GuardBreak ? BFGameplayTags::Event_GuardBreak : BFGameplayTags::Event_GuardHit;
	UE_LOG(LogBossFight, Log, TEXT("BFGuard blocked attack=%s attacker=%s cost=%.2f waived=%d stamina_before=%.2f stamina_after=%.2f outcome=%s frame=%llu time=%.4f"), *GetNameSafe(&Attack),
		*GetNameSafe(Attacker), Attack.GuardStaminaCost, bWaived ? 1 : 0, StaminaBefore, GetStamina(), *EventTag.ToString(), GFrameCounter, GetWorld()->GetTimeSeconds());

	FGameplayEventData Payload;
	Payload.EventTag = EventTag;
	Payload.Instigator = Attacker;
	Payload.Target = this;
	Payload.OptionalObject = &Attack;
	Payload.EventMagnitude = Attack.GuardStaminaCost;
	ASC->HandleGameplayEvent(EventTag, &Payload);
	ExecuteHitSoundCue(Result.Outcome == EBFGuardOutcome::GuardBreak ? BFGameplayTags::GameplayCue_Player_GuardBreak : BFGameplayTags::GameplayCue_Player_GuardHit, &Attack, Attacker);
}

void ABFPlayerCharacter::HandleDamaged(const FGameplayEffectContextHandle& Context, float Damage)
{
	ExecuteHitSoundCue(Context);
	Super::HandleDamaged(Context, Damage);
}

void ABFPlayerCharacter::ExecuteHitSoundCue(const FGameplayEffectContextHandle& Context)
{
	const UBFAttackDefinition* Attack = Cast<UBFAttackDefinition>(Context.GetSourceObject());
	// The grade picks the impact weight and the pain voice. An attack without a definition reacts as a stagger, so it sounds like one.
	const bool bFire = Attack && Attack->DamageType == EBFDamageType::Fire;
	FGameplayTag CueTag;
	switch (BFHitReactionRules::GetHitGrade(Attack))
	{
	case EBFHitGrade::SmallBlow:
		CueTag = bFire ? BFGameplayTags::GameplayCue_Player_Hit_Fire_SmallBlow : BFGameplayTags::GameplayCue_Player_Hit_SmallBlow;
		break;
	case EBFHitGrade::LargeBlow:
		CueTag = bFire ? BFGameplayTags::GameplayCue_Player_Hit_Fire_LargeBlow : BFGameplayTags::GameplayCue_Player_Hit_LargeBlow;
		break;
	case EBFHitGrade::Faceplant:
		CueTag = bFire ? BFGameplayTags::GameplayCue_Player_Hit_Fire_Faceplant : BFGameplayTags::GameplayCue_Player_Hit_Faceplant;
		break;
	default:
		CueTag = bFire ? BFGameplayTags::GameplayCue_Player_Hit_Fire_Stagger : BFGameplayTags::GameplayCue_Player_Hit_Stagger;
		break;
	}
	ExecuteHitSoundCue(CueTag, Attack, Context.GetEffectCauser());
}

void ABFPlayerCharacter::ExecuteHitSoundCue(const FGameplayTag& CueTag, const UBFAttackDefinition* Attack, AActor* Attacker)
{
	UE_LOG(LogBossFight, Log, TEXT("BFHitSound cue=%s attack=%s attacker=%s played=%d frame=%llu time=%.4f"), *CueTag.ToString(), *GetNameSafe(Attack), *GetNameSafe(Attacker),
		Attack ? 1 : 0, GFrameCounter, GetWorld()->GetTimeSeconds());
	if (!Attack)
	{
		return;
	}
	FGameplayCueParameters Parameters;
	Parameters.SourceObject = Attack;
	Parameters.Instigator = Attacker;
	Parameters.EffectCauser = Attacker;
	GetBFAbilitySystemComponent()->ExecuteGameplayCue(CueTag, Parameters);
}

void ABFPlayerCharacter::SpendGuardStamina(float Cost, float Floor)
{
	if (!GuardCostEffect || Cost <= 0.f)
	{
		return;
	}
	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	const FGameplayEffectSpecHandle Spec = ASC->MakeOutgoingSpec(GuardCostEffect, 1.f, ASC->MakeEffectContext());
	if (!Spec.IsValid())
	{
		return;
	}
	Spec.Data->SetSetByCallerMagnitude(BFGameplayTags::SetByCaller_StaminaCost, -Cost);
	PlayerAttributes->SetActiveStaminaFloor(Floor);
	ASC->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	PlayerAttributes->SetActiveStaminaFloor(0.f);
}

void ABFPlayerCharacter::SetSprintInputHeld(bool bHeld)
{
	if (bSprintInputHeld == bHeld)
	{
		return;
	}
	bSprintInputHeld = bHeld;
	if (bHeld)
	{
		GetBFAbilitySystemComponent()->AbilityInputTagPressed(BFGameplayTags::InputTag_Dodge_Sprint);
	}
	else
	{
		GetBFAbilitySystemComponent()->AbilityInputTagReleased(BFGameplayTags::InputTag_Dodge_Sprint);
	}
}

void ABFPlayerCharacter::UpdateMovementMode()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!MovementSettings || !Movement)
	{
		return;
	}

	const bool bLockedOn = HasStateTag(BFGameplayTags::State_LockOn);
	const bool bSprinting = HasStateTag(BFGameplayTags::State_Sprint);
	const bool bActing = IsActing();
	FGameplayTagContainer OwnedTags;
	GetBFAbilitySystemComponent()->GetOwnedGameplayTags(OwnedTags);
	const bool bForceWalk = BFFlaskRules::ShouldForceWalk(OwnedTags, BFGameplayTags::State_Guard, BFGameplayTags::State_Recovering);
	const bool bWalkInput = BFPlayerMovementRules::ShouldWalk(bWalkHeld, MoveInput, MovementSettings->WalkInputThreshold);

	FBFMaxWalkSpeeds Speeds;
	Speeds.Walk = MovementSettings->WalkSpeed;
	Speeds.Run = MovementSettings->RunSpeed;
	Speeds.Sprint = MovementSettings->SprintSpeed;
	Speeds.LockOnWalk = MovementSettings->LockOnWalkSpeed;
	Speeds.LockOnRun = MovementSettings->LockOnRunSpeed;
	Movement->MaxWalkSpeed = BFPlayerMovementRules::SelectMaxWalkSpeed(bSprinting, bLockedOn, bWalkInput, bForceWalk, Speeds);

	Movement->MaxAcceleration = MovementSettings->MaxAcceleration;
	UpdateBraking();

	bFacingLockOnTarget = bLockedOn && !bSprinting && !bActing;
	Movement->bUseControllerDesiredRotation = false;
	Movement->bOrientRotationToMovement = !bFacingLockOnTarget && !bActing;
	Movement->RotationRate = FRotator(0.f, MovementSettings->RotationRateYaw, 0.f);
}

void ABFPlayerCharacter::UpdateBraking()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	if (!MovementSettings || !Movement)
	{
		return;
	}

	const bool bLockedOn = HasStateTag(BFGameplayTags::State_LockOn);
	const bool bDodging = HasStateTag(BFGameplayTags::State_Dodge);
	const bool bHasMoveInput = BFPlayerMovementRules::HasMoveInput(MoveInput);
	if (bDodging)
	{
		bWasMovingByInput = false;
	}
	else if (bHasMoveInput)
	{
		bWasMovingByInput = true;
	}

	const bool bStopBraking = BFPlayerMovementRules::ShouldUseStopBraking(bHasMoveInput, bWasMovingByInput, bLockedOn, bDodging);
	if (bStopBraking && !bWasStopBraking)
	{
		LatchStopBraking(GetVelocity().Size2D());
	}
	bWasStopBraking = bStopBraking;

	Movement->bUseSeparateBrakingFriction = true;
	if (bDodging)
	{
		Movement->BrakingDecelerationWalking = MovementSettings->DodgeBrakingDeceleration;
		Movement->BrakingFriction = MovementSettings->DodgeBrakingFriction;
	}
	else if (bStopBraking)
	{
		Movement->BrakingDecelerationWalking = StopBrakingDeceleration;
		Movement->BrakingFriction = StopBrakingFriction;
	}
	else
	{
		Movement->BrakingDecelerationWalking = MovementSettings->BrakingDecelerationWalking;
		Movement->BrakingFriction = MovementSettings->BrakingFriction;
	}
}

void ABFPlayerCharacter::LatchStopBraking(float Speed)
{
	const auto Point = [this](float GaitSpeed, EBFLocomotionGait Gait)
	{
		const FBFLocomotionStopSettings& Stop = MovementSettings->GetStopSettings(Gait);
		FBFStopBrakingPoint Result;
		Result.Speed = GaitSpeed;
		Result.Braking.Deceleration = Stop.BrakingDeceleration;
		Result.Braking.Friction = Stop.BrakingFriction;
		return Result;
	};

	LocomotionGait = BFPlayerMovementRules::SelectLocomotionGait(Speed, MovementSettings->WalkSpeed, MovementSettings->RunSpeed, MovementSettings->SprintSpeed);
	const FBFBraking Braking = BFPlayerMovementRules::InterpolateStopBraking(Speed,
		Point(MovementSettings->WalkSpeed, EBFLocomotionGait::Walk),
		Point(MovementSettings->RunSpeed, EBFLocomotionGait::Run),
		Point(MovementSettings->SprintSpeed, EBFLocomotionGait::Sprint));
	StopBrakingDeceleration = Braking.Deceleration;
	StopBrakingFriction = Braking.Friction;
}

void ABFPlayerCharacter::UpdateLockOnFacing(float DeltaSeconds)
{
	if (!MovementSettings)
	{
		return;
	}

	using namespace BFPlayerMovementRules;
	const bool bLockedOn = HasStateTag(BFGameplayTags::State_LockOn);
	const bool bSprinting = HasStateTag(BFGameplayTags::State_Sprint);
	const bool bStepTurn = IsStepTurnOn() && bLockedOn;
	const bool bHasMoveInput = HasMoveInput(MoveInput);
	const float BodyYaw = GetActorRotation().Yaw;
	const TOptional<float> TargetYaw = LockOn->GetFacingYaw();
	const FBFTurnInPlaceSettings TurnSettings = MovementSettings->GetTurnInPlaceSettings();

	FBFSprintStopInput StopInput;
	StopInput.bSprinting = bStepTurn && bSprinting;
	StopInput.bCanTurn = bStepTurn && bFacingLockOnTarget;
	StopInput.bHasMoveInput = bHasMoveInput;
	StopInput.bGuarding = HasStateTag(BFGameplayTags::State_Guard);
	StopInput.AngleOff = TargetYaw.IsSet() ? FMath::FindDeltaAngleDegrees(BodyYaw, TargetYaw.GetValue()) : 0.f;
	AdvanceSprintStopHold(SprintStopHold, TurnSettings, StopInput, DeltaSeconds);

	if (!bStepTurn || bSprinting || HasStateTag(BFGameplayTags::State_Dodge))
	{
		LockOnFacingLag = 0.f;
	}
	if (!StopInput.bCanTurn || bHasMoveInput || IsPlayingRootMotion())
	{
		TurnInPlace = FBFTurnInPlace();
	}
	if (!bFacingLockOnTarget || IsPlayingRootMotion())
	{
		return;
	}

	const float PromptYaw = StepLockOnFacingYaw(BodyYaw + LockOnFacingLag, TargetYaw, MovementSettings->RotationRateYaw, DeltaSeconds);
	float NewYaw = 0.f;
	if (bStepTurn && !bHasMoveInput)
	{
		const bool bWasTurning = TurnInPlace.bPlaying;
		NewYaw = StepTurnInPlace(TurnInPlace, TurnSettings, BodyYaw, TargetYaw, SprintStopHold.SecondsLeft.IsSet(), DeltaSeconds);
		if (TurnInPlace.bPlaying && !bWasTurning)
		{
			UE_LOG(LogBossFight, Log, TEXT("BFTurnInPlace start angle=%.1f turn_seconds=%.3f clip=%s guard=%d frame=%llu time=%.4f"), StopInput.AngleOff, TurnInPlace.TurnSeconds,
				*GetNameSafe(MovementSettings->GetTurnInPlaceClip(TurnInPlace).Clip), StopInput.bGuarding ? 1 : 0, GFrameCounter, GetWorld()->GetTimeSeconds());
		}
	}
	else
	{
		NewYaw = StepLockOnFacingYaw(BodyYaw, TargetYaw, MovementSettings->RotationRateYaw, DeltaSeconds);
	}
	LockOnFacingLag = FMath::FindDeltaAngleDegrees(NewYaw, PromptYaw);
	SetActorRotation(FRotator(0.f, NewYaw, 0.f));
}

void ABFPlayerCharacter::CatchUpLockOnFacing()
{
	if (LockOnFacingLag != 0.f)
	{
		SetActorRotation(FRotator(0.f, GetActorRotation().Yaw + LockOnFacingLag, 0.f));
		LockOnFacingLag = 0.f;
	}
}

void ABFPlayerCharacter::UpdateDodgeTurn(float DeltaSeconds)
{
	if (!DodgeTurnYaw.IsSet())
	{
		return;
	}
	if (!HasStateTag(BFGameplayTags::State_Dodge) || !MovementSettings)
	{
		DodgeTurnYaw.Reset();
		return;
	}

	const float TurnRate = MovementSettings->LockOnDodgeRollTurnRateYaw;
	const float CurrentYaw = GetActorRotation().Yaw;
	const float NewYaw = TurnRate > 0.f ? FMath::FixedTurn(CurrentYaw, DodgeTurnYaw.GetValue(), TurnRate * DeltaSeconds) : DodgeTurnYaw.GetValue();
	SetActorRotation(FRotator(0.f, NewYaw, 0.f));
}

void ABFPlayerCharacter::UpdateMoveCancel()
{
	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	FGameplayTagContainer OwnedTags;
	ASC->GetOwnedGameplayTags(OwnedTags);
	if (!BFInputBufferRules::ShouldMoveInputEndAction(BFPlayerMovementRules::HasMoveInput(MoveInput), OwnedTags, BFGameplayTags::State_CancelWindow_Move, IsFlaskPressQueued()))
	{
		return;
	}
	FGameplayTagContainer MoveCancelledAbilityTags;
	MoveCancelledAbilityTags.AddTag(BFGameplayTags::Ability_Player_Attack);
	MoveCancelledAbilityTags.AddTag(BFGameplayTags::Ability_Player_Dodge_DodgeRoll);
	MoveCancelledAbilityTags.AddTag(BFGameplayTags::Ability_Player_Dodge_Backstep);
	MoveCancelledAbilityTags.AddTag(BFGameplayTags::Ability_Player_Reaction_HitReact);
	MoveCancelledAbilityTags.AddTag(BFGameplayTags::Ability_Player_Recover);
	ASC->CancelAbilities(&MoveCancelledAbilityTags);
}

bool ABFPlayerCharacter::IsFlaskPressQueued() const
{
	const UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	return ASC && ASC->HasMatchingGameplayTag(BFGameplayTags::State_Recovering) && BFInputBufferRules::IsHeldForCancelWindow(ASC->GetBufferedInput(), BFGameplayTags::InputTag_Flask);
}

void ABFPlayerCharacter::UpdateAttackTurn(float DeltaSeconds)
{
	if (!CombatSettings || !HasStateTag(BFGameplayTags::State_TurnWindow))
	{
		return;
	}

	const FVector InputDirection = GetMoveInputWorldDirection();
	const TOptional<float> InputYaw = InputDirection.IsNearlyZero() ? TOptional<float>() : TOptional<float>(InputDirection.Rotation().Yaw);
	const TOptional<float> FacingYaw = BFAttackRules::SelectAttackFacingYaw(LockOn->GetFacingYaw(), InputYaw);
	if (!FacingYaw.IsSet())
	{
		return;
	}
	const auto Turn = [&](float Yaw)
	{
		return BFAttackRules::TurnTowardAttackFacing(Yaw, FacingYaw.GetValue(), CombatSettings->AttackTurnRateYaw, DeltaSeconds);
	};
	const float BodyYaw = GetActorRotation().Yaw;
	const float NewYaw = Turn(BodyYaw);
	LockOnFacingLag = FMath::FindDeltaAngleDegrees(NewYaw, Turn(BodyYaw + LockOnFacingLag));
	SetActorRotation(FRotator(0.f, NewYaw, 0.f));
}

bool ABFPlayerCharacter::HasStateTag(const FGameplayTag& Tag) const
{
	return GetBFAbilitySystemComponent()->HasMatchingGameplayTag(Tag);
}

float ABFPlayerCharacter::GetStamina() const
{
	return GetBFAbilitySystemComponent()->GetNumericAttribute(UBFPlayerAttributeSet::GetStaminaAttribute());
}

void ABFPlayerCharacter::OnStaminaChanged(const FOnAttributeChangeData& Change)
{
	if (Change.NewValue < Change.OldValue)
	{
		RestartStaminaRegenDelay();
	}
}

void ABFPlayerCharacter::RestartStaminaRegenDelay()
{
	if (!StaminaRegenDelayEffect)
	{
		return;
	}

	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	const FActiveGameplayEffectHandle Previous = StaminaRegenDelayHandle;
	StaminaRegenDelayHandle = ASC->ApplyGameplayEffectToSelf(StaminaRegenDelayEffect->GetDefaultObject<UGameplayEffect>(), 1.f, ASC->MakeEffectContext());
	if (Previous.IsValid())
	{
		ASC->RemoveActiveGameplayEffect(Previous);
	}
}

void ABFPlayerCharacter::OnStaminaRegenHoldTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	UpdateStaminaRegenHold();
}

void ABFPlayerCharacter::UpdateStaminaRegenHold()
{
	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	FGameplayTagContainer OwnedTags;
	ASC->GetOwnedGameplayTags(OwnedTags);
	switch (BFStaminaRules::GetRegenHoldChange(bStaminaRegenHeld, OwnedTags, StaminaRegenHoldTags))
	{
	case EBFStaminaRegenHoldChange::Begin:
		bStaminaRegenHeld = true;
		ASC->AddLooseGameplayTag(BFGameplayTags::State_StaminaRegenDelay);
		break;
	case EBFStaminaRegenHoldChange::End:
		bStaminaRegenHeld = false;
		RestartStaminaRegenDelay();
		ASC->RemoveLooseGameplayTag(BFGameplayTags::State_StaminaRegenDelay);
		break;
	case EBFStaminaRegenHoldChange::None:
		break;
	}
}
