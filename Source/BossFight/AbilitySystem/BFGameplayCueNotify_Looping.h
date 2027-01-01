#pragma once

#include "GameplayCueNotify_Looping.h"
#include "BFGameplayCueNotify_Looping.generated.h"

class UBFFloorMarkSettings;

// A looping GameplayCue that also sets Niagara user parameters and a relative rotation on the effects it spawns, so a cue asset
// can tune an effect it shares with others (the line breath shortens the dragon flame with User.Lifetime and turns it along the
// snout). Data only; blueprints fill the values.
UCLASS(Abstract)
class BOSSFIGHT_API ABFGameplayCueNotify_Looping : public AGameplayCueNotify_Looping
{
	GENERATED_BODY()

public:
	// Float user parameters set on every Niagara component of the looping effects, by name without the "User." prefix.
	UPROPERTY(EditDefaultsOnly, Category = "Niagara")
	TMap<FName, float> NiagaraFloatParameters;

	// The float user parameter that gets where the target was at the start of the cue's notify: cm ahead of where it is now, so below 0 for
	// a target that moves forward. The cue comes on with the first frame past that start, so without this the place of a burst depends on
	// the frame rate.
	UPROPERTY(EditDefaultsOnly, Category = "Niagara")
	FName StartAheadParameter;

	// The removal takes the particles that still live with it. Without this they live out their lifetimes.
	UPROPERTY(EditDefaultsOnly, Category = "Niagara")
	bool bParticlesEndAtOnce = false;

	// Puts the looping effects at RelativeLocation and RelativeRotation from the socket they attach to. The placement's rotation
	// override sets a world rotation, and an attached spawn keeps the cue's location as an offset, so neither can aim an effect
	// along a bone.
	UPROPERTY(EditDefaultsOnly, Category = "Placement")
	bool bSetRelativeTransform = false;

	UPROPERTY(EditDefaultsOnly, Category = "Placement", meta = (EditCondition = "bSetRelativeTransform", Units = "cm"))
	FVector RelativeLocation = FVector::ZeroVector;

	UPROPERTY(EditDefaultsOnly, Category = "Placement", meta = (EditCondition = "bSetRelativeTransform"))
	FRotator RelativeRotation = FRotator::ZeroRotator;

	// Spreads the looping effects evenly over FanDegrees from edge to edge around RelativeRotation, in the order they are listed.
	UPROPERTY(EditDefaultsOnly, Category = "Placement", meta = (EditCondition = "bSetRelativeTransform", ClampMin = 0.0, ClampMax = 180.0, Units = "deg"))
	float FanDegrees = 0.f;

	// The side the fan opens toward, in the socket's space. The last effect points to this side.
	UPROPERTY(EditDefaultsOnly, Category = "Placement", meta = (EditCondition = "bSetRelativeTransform"))
	FVector FanSide = FVector::RightVector;

	// The marks that the cue and its looping effects leave on the floor. Empty leaves none.
	UPROPERTY(EditDefaultsOnly, Category = "Floor Marks")
	TObjectPtr<const UBFFloorMarkSettings> FloorMarks;

	// The next removal leaves the removal effects out. The looping effects end as they always do. Coming on again forgets this.
	void EndWithoutRemovalEffects() { bSkipRemovalEffects = true; }

	// The effects that end with the cue. An effect that did not spawn leaves a null pointer.
	const TArray<TObjectPtr<UFXSystemComponent>>& GetLoopingEffects() const { return LoopingSpawnResults.FxSystemComponents; }

protected:
	virtual bool WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) override;
	virtual bool OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Parameters) override;

private:
	// SecondsSinceStart is how long before the end of this frame's movement the notify started.
	void SetStartAhead(const AActor& Target, float SecondsSinceStart);

	bool bSkipRemovalEffects = false;
};
