#include "Arena/BFArenaBoundary.h"

#include "Arena/BFArenaBoundaryRules.h"
#include "Arena/BFArenaBoundarySettings.h"
#include "BossFight.h"
#include "Combat/BFCollisionChannels.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// Transient: the rings are rebuilt from the settings, never saved with the map.
	// The object type is a channel of its own: a boss projectile bursts on every WorldStatic and WorldDynamic object, seen or not.
	UInstancedStaticMeshComponent* CreateRing(AActor& Owner, FName Name, UStaticMesh* Block, ECollisionChannel ObjectType)
	{
		UInstancedStaticMeshComponent* Ring = Owner.CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name, true);
		Ring->SetFlags(RF_Transient);
		Ring->SetupAttachment(Owner.GetRootComponent());
		Ring->SetMobility(EComponentMobility::Static);
		Ring->SetStaticMesh(Block);
		Ring->SetCanEverAffectNavigation(false);
		Ring->SetVisibility(false);
		Ring->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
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

	PlayerBounds = CreateRing(*this, TEXT("PlayerBounds"), Cube.Object, BFCollisionChannels::PlayerBounds);
	BossBounds = CreateRing(*this, TEXT("BossBounds"), Cube.Object, BFCollisionChannels::BossBounds);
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

	UE_CLOG(!Settings, LogBossFight, Error, TEXT("BFArenaBoundary %s has no settings: nothing is stopped and no move is reachable."), *GetName());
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
	const auto Rebuild = [this](UInstancedStaticMeshComponent& Ring, float Radius)
	{
		Ring.ClearInstances();
		const TArray<FTransform> Blocks = BFArenaBoundaryRules::MakeRingBlocks(Radius, Settings->RingHeight, Settings->RingThickness, Settings->RingSegments);
		UE_CLOG(Blocks.IsEmpty(), LogBossFight, Error, TEXT("BFArenaBoundary %s: the ring %s of radius %.0f and height %.0f has no blocks and stops nothing."), *GetName(), *Ring.GetName(), Radius, Settings->RingHeight);
		Ring.AddInstances(Blocks, false);
	};
	if (!Settings)
	{
		for (UInstancedStaticMeshComponent* Ring : { PlayerBounds.Get(), BossBounds.Get() })
		{
			Ring->ClearInstances();
		}
		return;
	}
	Rebuild(*PlayerBounds, Settings->Radius);
	Rebuild(*BossBounds, Settings->Radius - Settings->BossMargin);
}
