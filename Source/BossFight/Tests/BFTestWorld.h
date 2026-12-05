#pragma once

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"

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

	UWorld* Get() const { return World; }

private:
	UWorld* World = nullptr;
};

#endif
