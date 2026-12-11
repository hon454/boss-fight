#include "Tests/BFTestLockOnTarget.h"

#if WITH_EDITOR

#include "BossFight.h"
#include "Combat/BFLockOnTargeting.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

ABFTestLockOnTarget::ABFTestLockOnTarget()
{
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	RootComponent = Mesh;
}

void ABFTestLockOnTarget::AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector)
{
	ABFTestLockOnTarget* This = CastChecked<ABFTestLockOnTarget>(InThis);
	Collector.AddReferencedObject(This->Mesh);
	Super::AddReferencedObjects(InThis, Collector);
}

void ABFTestLockOnTarget::Configure(USkeletalMesh* InMesh, const TArray<FName>& InBoneNames)
{
	Mesh->SetSkeletalMesh(InMesh);
	Points.Reset();
	for (const FName BoneName : InBoneNames)
	{
		Points.Add({ BoneName });
	}
	UE_LOG(LogBossFight, Log, TEXT("BFTestLockOnTarget configured actor=%s mesh=%s points=%d location=%s"), *GetName(), *GetNameSafe(InMesh), Points.Num(),
		*GetActorLocation().ToCompactString());
}

ABFTestLockOnTarget* ABFTestLockOnTarget::SpawnTestTarget(const UObject* WorldContextObject, USkeletalMesh* InMesh, FTransform InTransform, const TArray<FName>& InBoneNames)
{
	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::LogAndReturnNull);
	if (!World)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	ABFTestLockOnTarget* Target = World->SpawnActor<ABFTestLockOnTarget>(ABFTestLockOnTarget::StaticClass(), InTransform, Params);
	if (Target)
	{
		Target->Configure(InMesh, InBoneNames);
	}
	return Target;
}

FVector ABFTestLockOnTarget::GetPointLocationForTest(FName BoneName) const
{
	return BFLockOnTargeting::GetPointLocation(*this, BoneName);
}

#endif
