#include "Player/BFGameMode.h"

#include "Character/BFPlayerCharacter.h"
#include "Player/BFPlayerController.h"

ABFGameMode::ABFGameMode()
{
	DefaultPawnClass = ABFPlayerCharacter::StaticClass();
	PlayerControllerClass = ABFPlayerController::StaticClass();
}
