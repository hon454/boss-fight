#pragma once

#if WITH_EDITOR

#include "Combat/BFTargetable.h"
#include "GameFramework/Actor.h"
#include "BFTestLockOnTarget.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;

UCLASS(NotBlueprintable)
class ABFTestLockOnTarget : public AActor, public IBFTargetable
{
	GENERATED_BODY()

public:
	ABFTestLockOnTarget();

	static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);

	virtual TConstArrayView<FBFLockOnPoint> GetLockOnPoints() const override { return Points; }

	UFUNCTION(BlueprintCallable, Category = "Test Lock-On Target")
	void Configure(USkeletalMesh* InMesh, const TArray<FName>& InBoneNames);

	UFUNCTION(BlueprintCallable, Category = "Test Lock-On Target", meta = (WorldContext = "WorldContextObject"))
	static ABFTestLockOnTarget* SpawnTestTarget(const UObject* WorldContextObject, USkeletalMesh* InMesh, FTransform InTransform, const TArray<FName>& InBoneNames);

	UFUNCTION(BlueprintCallable, Category = "Test Lock-On Target")
	FVector GetPointLocationForTest(FName BoneName) const;

	USkeletalMeshComponent* GetMesh() const { return Mesh; }

private:
	TObjectPtr<USkeletalMeshComponent> Mesh;
	TArray<FBFLockOnPoint> Points;
};

#endif
