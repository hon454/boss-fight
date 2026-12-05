#pragma once

#include "Kismet/BlueprintFunctionLibrary.h"
#include "BFAnimationAuthoringLibrary.generated.h"

class UAnimationAsset;
class USkeleton;

UCLASS(NotBlueprintable, HideDropdown)
class UBFAnimationAuthoringLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

#if WITH_EDITOR
public:
	UFUNCTION(BlueprintCallable, Category = "BossFight|Authoring")
	static bool ReplaceSkeleton(UAnimationAsset* Asset, USkeleton* NewSkeleton);
#endif
};
