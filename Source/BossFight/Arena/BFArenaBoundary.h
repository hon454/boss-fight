#pragma once

#include "GameFramework/Actor.h"
#include "BFArenaBoundary.generated.h"

class UBFArenaBoundarySettings;
class UInstancedStaticMeshComponent;

// The circle the player stays in, and the rings around and inside it. Its centre is the actor's location, at floor height.
UCLASS()
class BOSSFIGHT_API ABFArenaBoundary : public AActor
{
	GENERATED_BODY()

public:
	ABFArenaBoundary();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void PostInitializeComponents() override;

	// False in a world without a boundary.
	static bool CanReach(const UWorld* World, const FVector& Start, const FVector& Direction, float Distance);

	bool CanReach(const FVector& Start, const FVector& Direction, float Distance) const;

	const UBFArenaBoundarySettings* GetSettings() const { return Settings; }
	void SetSettings(const UBFArenaBoundarySettings* InSettings) { Settings = InSettings; }

private:
	void RebuildRings();

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Boundary", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<const UBFArenaBoundarySettings> Settings;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Curb;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Wall;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> PlayerBounds;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> BossBounds;
};
