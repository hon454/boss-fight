#include "Character/BFCharacterBase.h"

#include "AbilitySystem/BFAttributeSet.h"
#include "AbilitySystem/BFCombatAttributeSet.h"
#include "AbilitySystem/BFGameplayTags.h"
#include "Abilities/GameplayAbilityTypes.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Character/BFContactShadeComponent.h"
#include "Footstep/BFFootstepComponent.h"
#include "GameplayEffect.h"

namespace
{
	constexpr float DefaultEffectLevel = 1.f;
}

ABFCharacterBase::ABFCharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AbilitySystemComponent = CreateDefaultSubobject<UBFAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	FootstepComponent = CreateDefaultSubobject<UBFFootstepComponent>(TEXT("FootstepComponent"));
	ContactShade = CreateDefaultSubobject<UBFContactShadeComponent>(TEXT("ContactShade"));
}

UAbilitySystemComponent* ABFCharacterBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ABFCharacterBase::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	AbilitySystemComponent->InitAbilityActorInfo(this, this);
}

void ABFCharacterBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	AbilitySystemComponent->RefreshAbilityActorInfo();
}

void ABFCharacterBase::BeginPlay()
{
	Super::BeginPlay();

	TArray<const UGameplayEffect*> Effects;
	for (const TSubclassOf<UGameplayEffect>& EffectClass : StartupEffects)
	{
		if (EffectClass)
		{
			Effects.Add(EffectClass->GetDefaultObject<UGameplayEffect>());
		}
	}
	InitializeAttributes(Effects);

	for (const FBFAbilityGrant& Grant : StartupAbilities)
	{
		AbilitySystemComponent->GrantAbility(Grant);
	}

	BindHPNotifications();
}

void ABFCharacterBase::BindHPNotifications()
{
	for (UAttributeSet* Set : AbilitySystemComponent->GetSpawnedAttributes())
	{
		if (UBFCombatAttributeSet* CombatSet = Cast<UBFCombatAttributeSet>(Set))
		{
			CombatSet->OnDamaged.AddUObject(this, &ThisClass::HandleDamaged);
			CombatSet->OnOutOfHP.AddUObject(this, &ThisClass::HandleOutOfHP);
		}
	}
}

void ABFCharacterBase::HandleDamaged(const FGameplayEffectContextHandle& Context, float Damage)
{
	SendHPEvent(BFGameplayTags::Event_Damaged, Context, Damage);
}

void ABFCharacterBase::HandleOutOfHP(const FGameplayEffectContextHandle& Context, float Damage)
{
	SendHPEvent(BFGameplayTags::Event_Death, Context, Damage);
}

void ABFCharacterBase::SendHPEvent(const FGameplayTag& EventTag, const FGameplayEffectContextHandle& Context, float Damage)
{
	FGameplayEventData Payload;
	Payload.EventTag = EventTag;
	Payload.Instigator = Context.GetEffectCauser();
	Payload.Target = this;
	Payload.EventMagnitude = Damage;
	Payload.ContextHandle = Context;
	AbilitySystemComponent->HandleGameplayEvent(EventTag, &Payload);
}

void ABFCharacterBase::FillAllVitalsToMax()
{
	for (UAttributeSet* Set : AbilitySystemComponent->GetSpawnedAttributes())
	{
		if (UBFAttributeSet* BFSet = Cast<UBFAttributeSet>(Set))
		{
			BFSet->FillVitalsToMax();
		}
	}
}

void ABFCharacterBase::InitializeAttributes(TConstArrayView<const UGameplayEffect*> Effects)
{
	const FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
	for (const UGameplayEffect* Effect : Effects)
	{
		AbilitySystemComponent->ApplyGameplayEffectToSelf(Effect, DefaultEffectLevel, Context);
	}

	FillAllVitalsToMax();
}

USceneComponent* ABFCharacterBase::GetHitShakeComponent() const
{
	return GetMesh();
}

bool ABFCharacterBase::IsGuardingAgainst(const AActor* Attacker, bool bFromAnySide) const
{
	return false;
}

void ABFCharacterBase::HandleGuardedHit(const UBFAttackDefinition& Attack, AActor* Attacker)
{
}
