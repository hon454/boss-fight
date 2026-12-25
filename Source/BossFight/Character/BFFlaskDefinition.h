#pragma once

#include "Engine/DataAsset.h"
#include "BFFlaskDefinition.generated.h"

class UMaterialInterface;
class UStaticMesh;

// The Flask as the player sees it. The bottle held while drinking: its mesh, the socket on the player's mesh it hangs on, and the materials
// of its full and empty states keyed by material slot name. The place of the heal cue on the player.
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

	// Above the centre of the capsule. A cue notify has no offset of its own.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Flask", meta = (ClampMin = -90.0, ClampMax = 90.0, Units = "cm"))
	float HealCueHeight = 0.f;
};
