#pragma once

#include "GameFramework/GameModeBase.h"
#include "BFGameMode.generated.h"

class UBFBattleMusicComponent;

UCLASS()
class BOSSFIGHT_API ABFGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ABFGameMode();

	const UBFBattleMusicComponent* GetBattleMusic() const { return BattleMusic; }

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Music", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBFBattleMusicComponent> BattleMusic;
};
