#pragma once

#include "Boss/BFBossWind.h"
#include "Components/ActorComponent.h"
#include "BFBossWindComponent.generated.h"

class UBFBossWindSettings;

// Holds the gusts the boss's movements blew last and writes them to the parameter collection. It only draws: nothing here moves an actor. Its time
// is the boss's, so a gust stops with the boss in a hit stop.
UCLASS(ClassGroup = "BossFight")
class BOSSFIGHT_API UBFBossWindComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFBossWindComponent();

	// Empty blows nothing.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wind")
	TObjectPtr<const UBFBossWindSettings> Settings;

	// The wind comes from the source and spreads over the floor under it.
	void Blow(EBFBossWind Kind, const FVector& Source, double FloorZ);
	void ResetForRetry();

	TConstArrayView<FBFBossWindGust> GetGusts() const { return Gusts; }

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void WriteGusts() const;

	TArray<FBFBossWindGust> Gusts;
};
