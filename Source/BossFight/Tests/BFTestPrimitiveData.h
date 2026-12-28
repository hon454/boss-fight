#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Components/MeshComponent.h"
#include "Materials/MaterialInterface.h"

namespace BFTestPrimitiveData
{
	// The slot a scalar parameter reads in the custom primitive data, or INDEX_NONE for a parameter the material lacks or keeps to itself.
	inline int32 FindIndex(const UMaterialInterface* Material, FName Parameter)
	{
		FMaterialParameterMetadata Metadata;
		return Material && Material->GetParameterValue(EMaterialParameterType::Scalar, FMemoryImageMaterialParameterInfo(Parameter), Metadata) ? Metadata.PrimitiveDataIndex : INDEX_NONE;
	}

	// What the first material of the mesh draws for the parameter. Unset data draws as 0. -1 when the material does not read the parameter there.
	inline float Read(const UMeshComponent& Mesh, FName Parameter)
	{
		const int32 Index = FindIndex(Mesh.GetMaterial(0), Parameter);
		const TArray<float>& Data = Mesh.GetCustomPrimitiveData().Data;
		return Index == INDEX_NONE ? -1.f : Data.IsValidIndex(Index) ? Data[Index] : 0.f;
	}
}

#endif
