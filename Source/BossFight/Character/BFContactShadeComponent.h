#pragma once

#include "Components/ActorComponent.h"
#include "BFContactShadeComponent.generated.h"

class UBFContactShadeSettings;
class UDecalComponent;

// Dark spots on the floor under the owner's bones. Where the floor is in shade no cast shadow shows, and the feet look as if they float.
UCLASS(ClassGroup = "BossFight")
class BOSSFIGHT_API UBFContactShadeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

	// Puts the settings' values on the spots again. The bones stay the ones of the start of play.
	void ApplySettings();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Contact Shade")
	TObjectPtr<const UBFContactShadeSettings> Settings;

private:
	// By the index of the spot. Null for a spot that could not be made.
	UPROPERTY(Transient)
	TArray<TObjectPtr<UDecalComponent>> Decals;
};
