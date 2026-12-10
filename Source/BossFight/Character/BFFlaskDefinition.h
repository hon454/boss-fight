#pragma once

#include "Engine/DataAsset.h"
#include "BFFlaskDefinition.generated.h"

class UMaterialInterface;
class UStaticMesh;

// The Flask bottle the player holds while drinking: its mesh, the socket on the player's mesh it hangs on, and the
// materials of its full and empty states keyed by material slot name.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFFlaskDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	TObjectPtr<UStaticMesh> Mesh;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	FName SocketName;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	TMap<FName, TObjectPtr<UMaterialInterface>> FullMaterials;

	// Prepared for the empty Flask behaviour (no charges). Nothing switches to it yet.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask")
	TMap<FName, TObjectPtr<UMaterialInterface>> EmptyMaterials;
};
