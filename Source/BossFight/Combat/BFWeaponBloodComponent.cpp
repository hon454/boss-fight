#include "Combat/BFWeaponBloodComponent.h"

#include "Components/SkeletalMeshComponent.h"

UBFWeaponBloodComponent::UBFWeaponBloodComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

void UBFWeaponBloodComponent::SetWeapon(USkeletalMeshComponent* InWeaponMesh, const FBFWeaponBlood& InBlood)
{
	WeaponMesh = InWeaponMesh;
	Blood = InBlood;
	Write();
}

void UBFWeaponBloodComponent::Bloody()
{
	Amount = { 1.f, 0.f, 0.f };
	Write();
	SetComponentTickEnabled(true);
}

void UBFWeaponBloodComponent::Clean()
{
	Amount = FBFFade();
	Write();
	SetComponentTickEnabled(false);
}

void UBFWeaponBloodComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	Amount.Elapsed += DeltaTime;
	Write();
	SetComponentTickEnabled(!BFFadeRules::IsDone(Amount, Blood.FadeSeconds));
}

void UBFWeaponBloodComponent::Write() const
{
	if (WeaponMesh && !Blood.AmountParameter.IsNone())
	{
		WeaponMesh->SetScalarParameterForCustomPrimitiveData(Blood.AmountParameter, BFFadeRules::Evaluate(Amount, Blood.FadeSeconds));
	}
}
