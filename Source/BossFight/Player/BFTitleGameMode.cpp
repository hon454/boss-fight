#include "Player/BFTitleGameMode.h"

ABFTitleGameMode::ABFTitleGameMode()
{
	DefaultPawnClass = nullptr;
	SpectatorClass = nullptr;
}

bool ABFTitleGameMode::PlayerCanRestart_Implementation(APlayerController* Player)
{
	return false;
}
