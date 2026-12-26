#include "Arena/BFArenaBoundary.h"

#include "Arena/BFArenaBoundaryRules.h"
#include "Arena/BFArenaBoundarySettings.h"
#include "BossFight.h"
#include "Combat/BFCollisionChannels.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Transient: the rings are rebuilt from the settings, never saved with the map.
	UInstancedStaticMeshComponent* CreateRing(AActor& Owner, FName Name, UStaticMesh* Block)
	{
		UInstancedStaticMeshComponent* Ring = Owner.CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name, true);
		Ring->SetFlags(RF_Transient);
		Ring->SetupAttachment(Owner.GetRootComponent());
		Ring->SetMobility(EComponentMobility::Static);
		Ring->SetStaticMesh(Block);
		Ring->SetCanEverAffectNavigation(false);
		Ring->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		return Ring;
	}

	// The object type is a channel of its own: a boss projectile bursts on every WorldStatic and WorldDynamic object, seen or not.
	UInstancedStaticMeshComponent* CreateHiddenRing(AActor& Owner, FName Name, UStaticMesh* Block, ECollisionChannel ObjectType)
	{
		UInstancedStaticMeshComponent* Ring = CreateRing(Owner, Name, Block);
		Ring->SetVisibility(false);
		Ring->SetCollisionObjectType(ObjectType);
		Ring->SetCollisionResponseToAllChannels(ECR_Ignore);
		Ring->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		return Ring;
	}
}

ABFArenaBoundary::ABFArenaBoundary()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent->SetMobility(EComponentMobility::Static);

	Curb = CreateRing(*this, TEXT("Curb"), Cube.Object);
	Curb->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Wall = CreateRing(*this, TEXT("Wall"), Cube.Object);
	PlayerBounds = CreateHiddenRing(*this, TEXT("PlayerBounds"), Cube.Object, BFCollisionChannels::PlayerBounds);
	BossBounds = CreateHiddenRing(*this, TEXT("BossBounds"), Cube.Object, BFCollisionChannels::BossBounds);
}

void ABFArenaBoundary::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	RebuildRings();
}

// A cooked game does not construct the actors of a loaded map again, so the game builds the rings here.
void ABFArenaBoundary::PostInitializeComponents()
{
	Super::PostInitializeComponents();

	UE_CLOG(!Settings, LogBossFight, Error, TEXT("BFArenaBoundary %s has no settings: there is no wall and no move is reachable."), *GetName());
	RebuildRings();
}

bool ABFArenaBoundary::CanReach(const UWorld* World, const FVector& Start, const FVector& Direction, float Distance)
{
	if (!World)
	{
		return false;
	}
	for (TActorIterator<ABFArenaBoundary> It(World); It; ++It)
	{
		return It->CanReach(Start, Direction, Distance);
	}
	return false;
}

bool ABFArenaBoundary::CanReach(const FVector& Start, const FVector& Direction, float Distance) const
{
	return Settings && BFArenaBoundaryRules::CanReach(GetActorLocation(), Settings->Radius, Settings->BodyMargin, Start, Direction, Distance);
}

float ABFArenaBoundary::GetBossRoom(const UWorld* World, const FVector& Start, const FVector& Direction, float Margin)
{
	if (World)
	{
		for (TActorIterator<ABFArenaBoundary> It(World); It; ++It)
		{
			if (It->Settings)
			{
				return BFArenaBoundaryRules::GetRoom(It->GetActorLocation(), It->Settings->Radius, It->Settings->BossMargin + Margin, Start, Direction);
			}
		}
	}
	return TNumericLimits<float>::Max();
}

FVector ABFArenaBoundary::FindWalkDirection(const UWorld* World, const FBFWalkQuery& Query)
{
	if (World)
	{
		for (TActorIterator<ABFArenaBoundary> It(World); It; ++It)
		{
			if (It->Settings)
			{
				return BFArenaBoundaryRules::FindWalkDirection(It->GetActorLocation(), It->Settings->Radius, It->Settings->BodyMargin, Query);
			}
		}
	}
	return BFArenaBoundaryRules::FindWalkDirection(Query.Start, UE_OLD_WORLD_MAX, 0.f, Query);
}

void ABFArenaBoundary::RebuildRings()
{
	const auto Rebuild = [this](UInstancedStaticMeshComponent& Ring, float Radius, float Height)
	{
		Ring.ClearInstances();
		Ring.SetMaterial(0, Settings->WallMaterial);
		const TArray<FTransform> Blocks = BFArenaBoundaryRules::MakeRingBlocks(Radius, Height, Settings->WallThickness, Settings->WallSegments);
		UE_CLOG(Blocks.IsEmpty(), LogBossFight, Error, TEXT("BFArenaBoundary %s: the ring %s of radius %.0f and height %.0f has no blocks and stops nothing."), *GetName(), *Ring.GetName(), Radius, Height);
		Ring.AddInstances(Blocks, false);
	};
	if (!Settings)
	{
		for (UInstancedStaticMeshComponent* Ring : { Curb.Get(), Wall.Get(), PlayerBounds.Get(), BossBounds.Get() })
		{
			Ring->ClearInstances();
		}
		return;
	}
	Rebuild(*Curb, Settings->Radius, Settings->CurbHeight);
	Rebuild(*Wall, Settings->Radius + Settings->WallSetback, Settings->WallHeight);
	Rebuild(*PlayerBounds, Settings->Radius, Settings->WallHeight);
	Rebuild(*BossBounds, Settings->Radius - Settings->BossMargin, Settings->WallHeight);
}
