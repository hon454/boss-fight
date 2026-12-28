#include "Boss/BFBossWoundComponent.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "Boss/BFBossWoundRules.h"
#include "Boss/BFBossWoundSettings.h"
#include "BossFight.h"
#include "Character/BFBossCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

UBFBossWoundComponent::UBFBossWoundComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UBFBossWoundComponent::BeginPlay()
{
	Super::BeginPlay();
	UAbilitySystemComponent* ASC = CastChecked<ABFBossCharacter>(GetOwner())->GetAbilitySystemComponent();
	ASC->GetGameplayAttributeValueChangeDelegate(UBFCombatAttributeSet::GetHPAttribute()).AddUObject(this, &ThisClass::OnHPChanged);
	ASC->GetGameplayAttributeValueChangeDelegate(UBFCombatAttributeSet::GetMaxHPAttribute()).AddUObject(this, &ThisClass::OnHPChanged);
	ResetForRetry();
}

void UBFBossWoundComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (!Settings)
	{
		SetComponentTickEnabled(false);
		return;
	}
	// Here and not when the HP changes: HP that is filled within one frame, at the spawn and at a retry, passes stages that never show.
	if (Wounds.Elapsed == 0.f && Wounds.From != Wounds.To)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFBossWounds from=%.2f to=%.2f frame=%llu time=%.4f"), Wounds.From, Wounds.To, GFrameCounter, GetWorld()->GetTimeSeconds());
	}
	Wounds.Elapsed += DeltaTime;
	EyesOut.Elapsed += DeltaTime;
	Write();
	SetComponentTickEnabled(!BFFadeRules::IsDone(Wounds, Settings->RevealSeconds) || !BFFadeRules::IsDone(EyesOut, Settings->EyesOutSeconds));
}

void UBFBossWoundComponent::PutOutEyes()
{
	if (Settings)
	{
		EyesOut = BFFadeRules::Redirect(EyesOut, 1.f, Settings->EyesOutSeconds);
		SetComponentTickEnabled(true);
	}
}

void UBFBossWoundComponent::ResetForRetry()
{
	const float Now = FindWounds();
	Wounds = { Now, Now, 0.f };
	EyesOut = FBFFade();
	Write();
	SetComponentTickEnabled(false);
}

void UBFBossWoundComponent::OnHPChanged(const FOnAttributeChangeData& Change)
{
	const float Target = FindWounds();
	if (!Settings || Target == Wounds.To)
	{
		return;
	}
	Wounds = BFFadeRules::Redirect(Wounds, Target, Settings->RevealSeconds);
	SetComponentTickEnabled(true);
}

float UBFBossWoundComponent::FindWounds() const
{
	const UAbilitySystemComponent* ASC = CastChecked<ABFBossCharacter>(GetOwner())->GetAbilitySystemComponent();
	return Settings ? BFBossWoundRules::FindWounds(Settings->Stages, ASC->GetNumericAttribute(UBFCombatAttributeSet::GetHPAttribute()), ASC->GetNumericAttribute(UBFCombatAttributeSet::GetMaxHPAttribute())) : 0.f;
}

void UBFBossWoundComponent::Write() const
{
	if (Settings)
	{
		USkeletalMeshComponent* Mesh = CastChecked<ABFBossCharacter>(GetOwner())->GetMesh();
		Mesh->SetScalarParameterForCustomPrimitiveData(Settings->WoundParameter, BFFadeRules::Evaluate(Wounds, Settings->RevealSeconds));
		Mesh->SetScalarParameterForCustomPrimitiveData(Settings->EyesOutParameter, BFFadeRules::Evaluate(EyesOut, Settings->EyesOutSeconds));
	}
}
