#include "Character/BFBossCharacter.h"

#include "AbilitySystem/BFBossAttributeSet.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayCueNotify_Looping.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Boss/AI/BFBossAIController.h"
#include "Boss/BFBossAnimInstance.h"
#include "Boss/BFBossBodyPushOutComponent.h"
#include "Boss/BFBossClawTrailComponent.h"
#include "Boss/BFBossCombatComponent.h"
#include "Boss/BFBossDeathFallComponent.h"
#include "Boss/BFBossHitReactionSettings.h"
#include "Boss/BFBossLocomotionComponent.h"
#include "Boss/BFBossProjectileComponent.h"
#include "Boss/BFBossVoiceComponent.h"
#include "Boss/BFBossWindComponent.h"
#include "Boss/BFBossWoundComponent.h"
#include "BossFight.h"
#include "Combat/BFAttackDefinition.h"
#include "Combat/BFCollisionChannels.h"
#include "Combat/BFHitSweepComponent.h"
#include "Combat/BFLockOnPointSet.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StateTreeAIComponent.h"
#include "Engine/CollisionProfile.h"
#include "EngineUtils.h"
#include "FXSystemComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "MotionWarpingComponent.h"
#include "Player/BFFightFlowSubsystem.h"
#include "Player/BFIntroSubsystem.h"
#include "StateTree.h"

ABFBossCharacter::ABFBossCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	CombatAttributes = CreateDefaultSubobject<UBFCombatAttributeSet>(TEXT("CombatAttributes"));
	BossAttributes = CreateDefaultSubobject<UBFBossAttributeSet>(TEXT("BossAttributes"));
	HitSweep = CreateDefaultSubobject<UBFHitSweepComponent>(TEXT("HitSweep"));
	Locomotion = CreateDefaultSubobject<UBFBossLocomotionComponent>(TEXT("Locomotion"));
	Combat = CreateDefaultSubobject<UBFBossCombatComponent>(TEXT("Combat"));
	BodyPushOut = CreateDefaultSubobject<UBFBossBodyPushOutComponent>(TEXT("BodyPushOut"));
	DeathFall = CreateDefaultSubobject<UBFBossDeathFallComponent>(TEXT("DeathFall"));
	ClawTrail = CreateDefaultSubobject<UBFBossClawTrailComponent>(TEXT("ClawTrail"));
	ClawTrail->SetupAttachment(GetMesh());
	Voice = CreateDefaultSubobject<UBFBossVoiceComponent>(TEXT("Voice"));
	Wounds = CreateDefaultSubobject<UBFBossWoundComponent>(TEXT("Wounds"));
	Wind = CreateDefaultSubobject<UBFBossWindComponent>(TEXT("Wind"));
	MotionWarping = CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarping"));
	AIControllerClass = ABFBossAIController::StaticClass();

	// Not on channel 1, the sun pools of Maps/Arena that the floor, the rocks and the player get.
	GetMesh()->SetLightingChannels(true, false, true);
	// The shade under its feet is a decal for the floor.
	GetMesh()->SetReceivesDecals(false);
	FloorShadow = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("FloorShadow"));
	FloorShadow->SetupAttachment(GetMesh());
	FloorShadow->SetLightingChannels(false, true, false);
	FloorShadow->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	FloorShadow->SetGenerateOverlapEvents(false);
	FloorShadow->SetCanEverAffectNavigation(false);
	FloorShadow->SetHiddenInGame(true);
	FloorShadow->SetCastHiddenShadow(true);
	FloorShadow->bCastShadowAsTwoSided = true;
	FloorShadow->SetVisibleInRayTracing(false);
	FloorShadow->SetAffectDynamicIndirectLighting(false);
	FloorShadow->SetAffectDistanceFieldLighting(false);
	FloorShadow->SetReceivesDecals(false);
	FloorShadow->bUseBoundsFromLeaderPoseComponent = true;

	// The player's weapon sweep traces HitDetection against the physics asset bodies.
	GetMesh()->SetCollisionResponseToChannel(BFCollisionChannels::HitDetection, ECR_Overlap);
	GetMesh()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// The physics asset bodies stop the player. The root capsule stands in the middle of the belly, so it lets the player through.
	GetMesh()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	GetCapsuleComponent()->SetCollisionResponseToChannel(BFCollisionChannels::BossBounds, ECR_Block);
	GetMesh()->CanCharacterStepUpOn = ECB_No;
	GetMesh()->SetWalkableSlopeOverride(FWalkableSlopeOverride(WalkableSlope_Unwalkable, 0.f));
}

TConstArrayView<FBFLockOnPoint> ABFBossCharacter::GetLockOnPoints() const
{
	return LockOnPoints ? TConstArrayView<FBFLockOnPoint>(LockOnPoints->Points) : TConstArrayView<FBFLockOnPoint>();
}

FVector ABFBossCharacter::SteadyLockOnPoint(FName BoneName, const FVector& Location) const
{
	const UBFBossAnimInstance* AnimInstance = GetBossAnimInstance();
	return AnimInstance && HitReaction && !HitReaction->bLockOnFollowsFlinch ? AnimInstance->GetFlinchRemoval(BoneName).TransformPosition(Location) : Location;
}

UBFBossAnimInstance* ABFBossCharacter::GetBossAnimInstance() const
{
	return Cast<UBFBossAnimInstance>(GetMesh()->GetAnimInstance());
}

void ABFBossCharacter::BeginPlay()
{
	Super::BeginPlay();

	StartTransform = GetActorTransform();
	FloorShadow->SetSkinnedAssetAndUpdate(GetMesh()->GetSkinnedAsset());
	FloorShadow->SetLeaderPoseComponent(GetMesh());

	UStateTreeAIComponent* StateTreeAI = GetStateTreeAI();
	if (AIStateTree && StateTreeAI && bStartAIOnBeginPlay)
	{
		StateTreeAI->StartLogic();
	}
}

UStateTreeAIComponent* ABFBossCharacter::GetStateTreeAI() const
{
	const ABFBossAIController* BossController = Cast<ABFBossAIController>(GetController());
	return BossController ? BossController->GetStateTreeAI() : nullptr;
}

void ABFBossCharacter::ResetForRetry()
{
	// Stopped first: the tree's tasks then let go of the attack and put no cooldown on.
	UStateTreeAIComponent* StateTreeAI = GetStateTreeAI();
	const bool bTreeWasRunning = StateTreeAI && StateTreeAI->IsRunning();
	if (bTreeWasRunning)
	{
		StateTreeAI->StopLogic(TEXT("Retry"));
	}

	// The fight that a retry cuts off is gone: a flame of it goes out without the sound of its end. The montages take their cues off in the next frame.
	TSet<const USceneComponent*> LoopingEffects;
	for (TActorIterator<ABFGameplayCueNotify_Looping> It(GetWorld()); It; ++It)
	{
		if (It->GetOwner() == this)
		{
			It->EndWithoutRemovalEffects();
			for (const UFXSystemComponent* Effect : It->GetLoopingEffects())
			{
				LoopingEffects.Add(Effect);
			}
		}
	}

	// The pause menu can restart while the dust of the fall is still in the air. The looping effects end with their cues. UNiagaraSystem::IsLooping
	// cannot tell the two apart: it is always false. A copy of the list, because an effect that ends leaves the mesh.
	const TArray<USceneComponent*> Attached = GetMesh()->GetAttachChildren();
	for (USceneComponent* Child : Attached)
	{
		UFXSystemComponent* Effect = Cast<UFXSystemComponent>(Child);
		if (Effect && !LoopingEffects.Contains(Effect))
		{
			Effect->DeactivateImmediate();
		}
	}

	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	ASC->CancelAllAbilities();
	ASC->CloseAllMontageWindows();
	if (UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance())
	{
		AnimInstance->StopAllMontages(0.f);
	}
	if (UBFBossAnimInstance* BossAnimInstance = GetBossAnimInstance())
	{
		BossAnimInstance->ResetHitReaction();
	}
	ASC->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(BFGameplayTags::Cooldown));
	// A tree started with State.Dead on goes to Dead.
	ASC->SetLooseGameplayTagCount(BFGameplayTags::State_Dead, 0);
	ASC->SetLooseGameplayTagCount(BFGameplayTags::State_IntroPending, 0);
	FillAllVitalsToMax();

	Locomotion->ResetForRetry();
	DeathFall->ResetForRetry();
	HitSweep->StopHitWindow();
	ClawTrail->ClearTrail();
	Wounds->ResetForRetry();
	Wind->ResetForRetry();
	if (UBFBossProjectileComponent* Projectiles = FindComponentByClass<UBFBossProjectileComponent>())
	{
		Projectiles->ClearAll();
	}

	TeleportTo(StartTransform.GetLocation(), StartTransform.Rotator(), false, true);
	GetCharacterMovement()->StopMovementImmediately();
	if (Controller)
	{
		Controller->SetControlRotation(StartTransform.Rotator());
	}

	if (bTreeWasRunning)
	{
		StateTreeAI->StartLogic();
	}

	FGameplayTagContainer OwnedTags;
	ASC->GetOwnedGameplayTags(OwnedTags);
	FString States(TEXT("none"));
#if WITH_GAMEPLAY_DEBUGGER
	if (StateTreeAI)
	{
		States = FString::JoinBy(StateTreeAI->GetActiveStateNames(), TEXT("/"), [](FName Name) { return Name.ToString(); });
	}
#endif
	UE_LOG(LogBossFight, Log, TEXT("BFBoss reset location=%s yaw=%.2f hp=%.2f tags=%s states=%s time=%.4f frame=%llu"), *GetActorLocation().ToCompactString(), GetActorRotation().Yaw,
		CombatAttributes->GetHP(), *OwnedTags.ToStringSimple(), *States, GetWorld()->GetTimeSeconds(), GFrameCounter);
}

void ABFBossCharacter::RequestAwaken() const
{
	SendStateTreeEvent(BFGameplayTags::Event_Awaken);
}

bool ABFBossCharacter::IsInState(const FGameplayTag& StateTag) const
{
	const UStateTreeAIComponent* StateTreeAI = GetStateTreeAI();
	return StateTreeAI && StateTreeAI->IsRunning() && GetAbilitySystemComponent()->HasMatchingGameplayTag(StateTag);
}

UAnimMontage* ABFBossCharacter::GetMontageIn(const FGameplayTag& StateTag) const
{
	const UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	return AnimInstance && IsInState(StateTag) ? AnimInstance->GetCurrentActiveMontage() : nullptr;
}

bool ABFBossCharacter::PlayAwakenFrom(float MontageSeconds, float PlayRate)
{
	const UAnimMontage* Montage = GetMontageIn(BFGameplayTags::State_Awaken);
	if (!Montage)
	{
		return false;
	}
	GetMesh()->GetAnimInstance()->Montage_SetPosition(Montage, MontageSeconds);
	SetAwakenPlayRate(PlayRate);
	return true;
}

void ABFBossCharacter::SetAwakenPlayRate(float PlayRate)
{
	if (const UAnimMontage* Montage = GetMontageIn(BFGameplayTags::State_Awaken))
	{
		GetMesh()->GetAnimInstance()->Montage_SetPlayRate(Montage, PlayRate);
	}
}

bool ABFBossCharacter::PlaySleepToEndIn(float Seconds)
{
	const UAnimMontage* Montage = GetMontageIn(BFGameplayTags::State_Dormant);
	if (!Montage)
	{
		return false;
	}
	const float Length = Montage->GetPlayLength();
	// A notify state that holds both places would stay open, and its breath would go on out of step with the chest.
	GetMesh()->GetAnimInstance()->EndNotifyStates();
	GetMesh()->GetAnimInstance()->Montage_SetPosition(Montage, Length - FMath::Fmod(FMath::Max(Seconds, 0.f), Length));
	return true;
}

void ABFBossCharacter::SetSleepPlayRate(float PlayRate)
{
	if (const UAnimMontage* Montage = GetMontageIn(BFGameplayTags::State_Dormant))
	{
		GetMesh()->GetAnimInstance()->Montage_SetPlayRate(Montage, PlayRate);
	}
}

void ABFBossCharacter::SetEyes(float OpenAlpha, const FRotator& Look) const
{
	if (UBFBossAnimInstance* AnimInstance = GetBossAnimInstance())
	{
		AnimInstance->SetEyes(OpenAlpha, Look);
	}
}

void ABFBossCharacter::SendStateTreeEvent(const FGameplayTag& EventTag) const
{
	UStateTreeAIComponent* StateTreeAI = GetStateTreeAI();
	if (StateTreeAI && StateTreeAI->IsRunning())
	{
		StateTreeAI->SendStateTreeEvent(EventTag);
	}
}

void ABFBossCharacter::PrepareHitReaction(const UBFBossAttackDefinition& Attack) const
{
	UBFBossAnimInstance* AnimInstance = GetBossAnimInstance();
	if (AnimInstance && HitReaction)
	{
		AnimInstance->SetHitReactionAttack(*HitReaction, Attack);
	}
}

void ABFBossCharacter::Flinch(const FGameplayEffectContextHandle& Context) const
{
	const FHitResult* Hit = Context.GetHitResult();
	const UBFAttackDefinition* Attack = Cast<UBFAttackDefinition>(Context.GetSourceObject());
	UBFBossAnimInstance* AnimInstance = GetBossAnimInstance();
	// The entrance plays as it was made: a hit wakes the sleeping boss and does not bend it.
	if (!HitReaction || !Hit || !Attack || !AnimInstance || IsInState(BFGameplayTags::State_Dormant) || IsInState(BFGameplayTags::State_Awaken))
	{
		return;
	}
	const AActor* Attacker = Context.GetEffectCauser() ? Context.GetEffectCauser() : Context.GetInstigator();
	FBFBossHitReactionHit Reaction;
	Reaction.Bone = Hit->BoneName;
	Reaction.Weight = Attack->Weight;
	Reaction.AttackerLocation = Attacker ? Attacker->GetActorLocation() : FVector(Hit->TraceStart);
	Reaction.ImpactPoint = Hit->ImpactPoint;
	Reaction.ImpactNormal = Hit->ImpactNormal;
	const bool bFlinches = AnimInstance->AddHitReaction(*HitReaction, Reaction);
	UE_LOG(LogBossFight, Log, TEXT("BFBossFlinch bone=%s attack=%s flinches=%d frame=%llu time=%.4f"), *Hit->BoneName.ToString(), *Attack->GetName(), bFlinches ? 1 : 0, GFrameCounter,
		GetWorld()->GetTimeSeconds());
}

void ABFBossCharacter::HandleDamaged(const FGameplayEffectContextHandle& Context, float Damage)
{
	Super::HandleDamaged(Context, Damage);
	Flinch(Context);
	if (UBFIntroSubsystem* Intro = GetWorld()->GetSubsystem<UBFIntroSubsystem>())
	{
		Intro->HandleBossDamaged(*this);
	}
	SendStateTreeEvent(BFGameplayTags::Event_Damaged);
}

void ABFBossCharacter::HandleOutOfHP(const FGameplayEffectContextHandle& Context, float Damage)
{
	Super::HandleOutOfHP(Context, Damage);

	UBFAbilitySystemComponent* ASC = GetBFAbilitySystemComponent();
	ASC->AddLooseGameplayTag(BFGameplayTags::State_Dead);
	if (UBFBossAnimInstance* AnimInstance = GetBossAnimInstance())
	{
		AnimInstance->LetGoOfHitReaction();
	}
	Wounds->PutOutEyes();
	// Before the attack is cancelled, which takes the speed of its jump away.
	DeathFall->BeginFall();
	// Cancel here so an attack in flight ends even without a StateTree (tests, cheats).
	ASC->CancelAllAbilities();
	// The tree goes to Dead on this event. A tree started later sees State.Dead and enters Dead too.
	SendStateTreeEvent(BFGameplayTags::Event_Death);
	Locomotion->StopMoving();
	UE_LOG(LogBossFight, Log, TEXT("BFBoss out of HP damage=%.2f frame=%llu"), Damage, GFrameCounter);
	if (UBFFightFlowSubsystem* FightFlow = GetWorld()->GetSubsystem<UBFFightFlowSubsystem>())
	{
		FightFlow->HandleBossDefeated(*this);
	}
}
