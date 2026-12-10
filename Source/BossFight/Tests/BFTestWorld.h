#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/WorldSettings.h"

namespace BFTestWorldData
{
	const TCHAR* const PlayerBlueprintClassPath = TEXT("/Game/_BossFight/Player/BP_PlayerCharacter.BP_PlayerCharacter_C");
}

class FBFTestWorld
{
public:
	FBFTestWorld()
	{
		World = UWorld::CreateWorld(EWorldType::Game, false);
		FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
		WorldContext.SetCurrentWorld(World);

		const FURL URL;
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
};

#endif
