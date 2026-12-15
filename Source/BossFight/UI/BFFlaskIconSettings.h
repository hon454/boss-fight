#pragma once

#include "Engine/DataAsset.h"
#include "BFFlaskIconSettings.generated.h"

enum class EBFFlaskFill : uint8;
class UTexture2D;

// The Flask icons the HUD shows for each fill level.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFFlaskIconSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UTexture2D* GetIcon(EBFFlaskFill Fill) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Icon")
	TObjectPtr<UTexture2D> FullIcon;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Icon")
	TObjectPtr<UTexture2D> HalfIcon;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Icon")
	TObjectPtr<UTexture2D> QuarterIcon;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Icon")
	TObjectPtr<UTexture2D> EmptyIcon;
};
