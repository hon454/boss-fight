#include "Character/BFContactShadeComponent.h"

#include "BossFight.h"
#include "Character/BFContactShadeSettings.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"

void UBFContactShadeComponent::BeginPlay()
{
	Super::BeginPlay();

	const ACharacter* Character = Cast<ACharacter>(GetOwner());
	USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
	if (!Mesh || !Settings)
	{
		return;
	}
	for (const FBFContactShadeSpot& Spot : Settings->Spots)
	{
		TObjectPtr<UDecalComponent>& Decal = Decals.AddDefaulted_GetRef();
		if (!Settings->Material || !Mesh->DoesSocketExist(Spot.Bone))
		{
			UE_LOG(LogBossFight, Error, TEXT("BFContactShade no spot owner=%s bone=%s material=%s"), *GetNameSafe(GetOwner()), *Spot.Bone.ToString(), *GetNameSafe(Settings->Material));
			continue;
		}
		Decal = NewObject<UDecalComponent>(GetOwner());
		Decal->SetDecalMaterial(UMaterialInstanceDynamic::Create(Settings->Material, Decal));
		Decal->SetFadeScreenSize(0.f);
		Decal->SetUsingAbsoluteRotation(true);
		Decal->SetUsingAbsoluteScale(true);
		Decal->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		Decal->SetupAttachment(Mesh, Spot.Bone);
		Decal->RegisterComponent();
	}
	ApplySettings();
}

void UBFContactShadeComponent::ApplySettings()
{
	for (int32 Index = 0; Settings && Index < Decals.Num() && Index < Settings->Spots.Num(); ++Index)
	{
		if (UDecalComponent* Decal = Decals[Index])
		{
			const FBFContactShadeSpot& Spot = Settings->Spots[Index];
			Decal->DecalSize = FVector(Spot.Reach, Spot.HalfWidth, Spot.HalfWidth);
			Decal->MarkRenderStateDirty();
			UMaterialInstanceDynamic* Material = CastChecked<UMaterialInstanceDynamic>(Decal->GetDecalMaterial());
			Material->SetScalarParameterValue(TEXT("Reach"), Spot.Reach);
			Material->SetScalarParameterValue(TEXT("Strength"), Spot.Opacity);
		}
	}
}
