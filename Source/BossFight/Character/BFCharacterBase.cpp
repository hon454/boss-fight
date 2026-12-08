#include "Character/BFCharacterBase.h"

#include "AbilitySystem/BFAttributeSet.h"
#include "GameplayEffect.h"

namespace
{
	constexpr float DefaultEffectLevel = 1.f;
}

ABFCharacterBase::ABFCharacterBase(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	AbilitySystemComponent = CreateDefaultSubobject<UBFAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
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
}

void ABFCharacterBase::InitializeAttributes(TConstArrayView<const UGameplayEffect*> Effects)
{
	const FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
	for (const UGameplayEffect* Effect : Effects)
	{
		AbilitySystemComponent->ApplyGameplayEffectToSelf(Effect, DefaultEffectLevel, Context);
	}

	for (UAttributeSet* Set : AbilitySystemComponent->GetSpawnedAttributes())
	{
		if (UBFAttributeSet* BFSet = Cast<UBFAttributeSet>(Set))
		{
			BFSet->FillVitalsToMax();
		}
	}
}

USceneComponent* ABFCharacterBase::GetHitShakeComponent() const
{
	return GetMesh();
}
