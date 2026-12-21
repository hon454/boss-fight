#include "CoreMinimal.h"

#if WITH_EDITOR

#include "BossFight.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Player/BFIntroSubsystem.h"

namespace
{
	const TCHAR* SkipIntroUsage = TEXT("bf.Cheat.SkipIntro. Ends the boss intro of this map for good, before or while it plays. The boss then wakes as after a retry. For captures and tests that go near the boss.");

	UWorld* FindSkipIntroGameWorld(UWorld* World)
	{
		if (World && World->IsGameWorld())
		{
			return World;
		}
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.World() && Context.World()->IsGameWorld())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	FAutoConsoleCommandWithWorldAndArgs SkipIntroCommand(
		TEXT("bf.Cheat.SkipIntro"),
		SkipIntroUsage,
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UWorld* GameWorld = FindSkipIntroGameWorld(World);
			UBFIntroSubsystem* Intro = GameWorld ? GameWorld->GetSubsystem<UBFIntroSubsystem>() : nullptr;
			if (!Intro)
			{
				UE_LOG(LogBossFight, Warning, TEXT("BFSkipIntro needs a running game world. %s"), SkipIntroUsage);
				return;
			}
			const bool bHadIntro = Intro->GetPhase() != EBFIntroPhase::Done;
			Intro->EndForGood();
			UE_LOG(LogBossFight, Log, TEXT("BFSkipIntro world=%s had_intro=%d"), *GameWorld->GetName(), bHadIntro ? 1 : 0);
		}));
}

#endif
