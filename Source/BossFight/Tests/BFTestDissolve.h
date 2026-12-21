#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace BFTestDissolve
{
	// The lowest Dissolve Amount over every material slot of the actor's skeletal meshes: 1 when nothing of it shows, 0 when a slot has
	// its own material.
	inline float GetLowestAmount(const AActor& Actor)
	{
		float Lowest = 1.f;
		int32 Slots = 0;
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(&Actor);
		for (const USkeletalMeshComponent* Mesh : Meshes)
		{
			for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
			{
				const UMaterialInstanceDynamic* Dissolve = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Index));
				float Amount = 0.f;
				if (!Dissolve || !Dissolve->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Dissolve Amount")), Amount))
				{
					Amount = 0.f;
				}
				Lowest = FMath::Min(Lowest, Amount);
				++Slots;
			}
		}
		return Slots > 0 ? Lowest : 0.f;
	}
}

#endif
