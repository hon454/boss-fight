#pragma once

#include "GameFramework/GameModeBase.h"
#include "BFGameMode.generated.h"

class UBFMusicComponent;

UCLASS()
class BOSSFIGHT_API ABFGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABFGameMode();

	const UBFMusicComponent* GetBattleMusic() const { return BattleMusic; }

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Music", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBFMusicComponent> BattleMusic;
};
