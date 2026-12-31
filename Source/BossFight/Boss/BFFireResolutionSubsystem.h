#pragma once

#include "GameplayTagContainer.h"
#include "Subsystems/WorldSubsystem.h"
#include "BFFireResolutionSubsystem.generated.h"

class UFXSystemComponent;

// Draws the translucency at half the resolution while a fire that covers the screen burns (Q-174). It belongs to the world, so the
// resolution comes back with the end of the world too.
UCLASS(Config = Game)
class BOSSFIGHT_API UBFFireResolutionSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// A cue came on with its effects. The fire burns until EndFire with the same source and until the last flame and smoke of the effects are gone after it.
	void BeginFire(const FGameplayTag& Cue, const UObject& Source, TConstArrayView<TObjectPtr<UFXSystemComponent>> Effects);
	void EndFire(const UObject& Source);

	bool IsHalved() const { return bHalved; }

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FFire
	{
		// Empty once the cue is off.
		TWeakObjectPtr<const UObject> Source;
		TArray<TWeakObjectPtr<UFXSystemComponent>> Effects;

		bool Burns() const;
	};

	// After every tick of the frame: Niagara is done with the effects then.
	void HandleWorldTicked(UWorld* World, ELevelTick TickType, float DeltaTime);
	void SetHalved(bool bInHalved);

	// The cues whose fire covers the screen.
	UPROPERTY(Config)
	TArray<FGameplayTag> Cues;

	TArray<FFire> Fires;
	FDelegateHandle TickedHandle;
	bool bHalved = false;
};
