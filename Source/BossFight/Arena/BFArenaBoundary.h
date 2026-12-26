#pragma once

#include "GameFramework/Actor.h"
#include "BFArenaBoundary.generated.h"

class UBFArenaBoundarySettings;
struct FBFWalkQuery;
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

	// How far the root of the boss can go before it comes within Margin of the ring that stops it. No limit in a world without a boundary.
	static float GetBossRoom(const UWorld* World, const FVector& Start, const FVector& Direction, float Margin);

	// BFArenaBoundaryRules::FindWalkDirection with the room up to the edge of CanReach. Without a boundary every direction has room.
	static FVector FindWalkDirection(const UWorld* World, const FBFWalkQuery& Query);

	const UBFArenaBoundarySettings* GetSettings() const { return Settings; }
	void SetSettings(const UBFArenaBoundarySettings* InSettings) { Settings = InSettings; }
	void RebuildRings();

private:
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
