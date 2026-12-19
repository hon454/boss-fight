#pragma once

#include "GameFramework/GameModeBase.h"
#include "BFTitleGameMode.generated.h"

// The title map's game mode: the player gets no pawn, neither a character nor a spectator. The HUD class comes from BP_TitleGameMode.
UCLASS()
class BOSSFIGHT_API ABFTitleGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABFTitleGameMode();

	virtual bool PlayerCanRestart_Implementation(APlayerController* Player) override;
};
