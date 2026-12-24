#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/WorldSettings.h"
#include "Tests/BFTestCues.h"

namespace BFTestWorldData
{
	const TCHAR* const PlayerBlueprintClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
}

class FBFTestWorld
{
public:
	// With a game mode class the world gets a game instance and that game mode, as a loaded map does: the game mode then finds
	// the APlayerStart actors a test places (AGameModeBase::FindPlayerStart). Timers then run on the game instance's timer manager.
	explicit FBFTestWorld(TSubclassOf<AGameModeBase> GameModeClass = nullptr)
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		// After the world: the cue manager may read its set anew as a world starts.
		BFTestCues::FinishLoading();
		FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
		WorldContext.SetCurrentWorld(World);

		const FURL URL;
		if (GameModeClass)
		{
			GameInstance = NewObject<UGameInstance>(GEngine);
			GameInstance->AddToRoot();
			WorldContext.OwningGameInstance = GameInstance;
			World->SetGameInstance(GameInstance);
			World->GetWorldSettings()->DefaultGameMode = GameModeClass;
			World->SetGameMode(URL);
		}
		World->InitializeActorsForPlay(URL);
		World->BeginPlay();
		if (!World->HasBegunPlay())
		{
			World->GetWorldSettings()->NotifyBeginPlay();
		}
	}

	~FBFTestWorld()
	{
		World->EndPlay(EEndPlayReason::Quit);
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
		if (GameInstance)
		{
			GameInstance->RemoveFromRoot();
		}
	}

	FBFTestWorld(const FBFTestWorld&) = delete;
	FBFTestWorld& operator=(const FBFTestWorld&) = delete;

	template <typename ActorType>
	ActorType* Spawn()
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<ActorType>(ActorType::StaticClass(), FTransform::Identity, Params);
	}

	// Puts a 600 m square floor under the character's capsule and lets it walk. Without a floor nothing brakes a character: the
	// speed that root motion leaves behind goes on. False if the floor does not spawn.
	bool StandOnFloor(ACharacter& Character)
	{
		// 100 cm a side.
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		const float HalfHeight = Character.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		AStaticMeshActor* Floor = Cube ? World->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(),
			FTransform(FRotator::ZeroRotator, Character.GetActorLocation() - FVector(0.f, 0.f, HalfHeight + 50.f), FVector(600.f, 600.f, 1.f)), Params) : nullptr;
		if (!Floor)
		{
			return false;
		}
		// A static component refuses a new mesh after spawn.
		Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Character.GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		return true;
	}

	template <typename CharacterType>
	CharacterType* SpawnWithBlueprintMesh(const TCHAR* BlueprintClassPath = BFTestWorldData::PlayerBlueprintClassPath)
	{
		const UClass* BlueprintClass = LoadClass<CharacterType>(nullptr, BlueprintClassPath);
		const CharacterType* BlueprintDefaults = BlueprintClass ? GetDefault<CharacterType>(BlueprintClass) : nullptr;
		USkeletalMesh* Mesh = BlueprintDefaults ? BlueprintDefaults->GetMesh()->GetSkeletalMeshAsset() : nullptr;
		if (!Mesh)
		{
			return nullptr;
		}

		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Params.CustomPreSpawnInitialization = [Mesh](AActor* Actor)
		{
			CastChecked<CharacterType>(Actor)->GetMesh()->SetSkeletalMesh(Mesh);
		};
		return World->SpawnActor<CharacterType>(CharacterType::StaticClass(), FTransform::Identity, Params);
	}

	UWorld* Get() const { return World; }

private:
	UWorld* World = nullptr;
	UGameInstance* GameInstance = nullptr;
};

#endif
