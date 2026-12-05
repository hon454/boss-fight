#pragma once

#include "Character/BFCharacterBase.h"
#include "BFBossCharacter.generated.h"

class UBFCombatAttributeSet;
class UBFBossAttributeSet;

UCLASS()
class BOSSFIGHT_API ABFBossCharacter : public ABFCharacterBase
{
	GENERATED_BODY()

public:
	ABFBossCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

private:
	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UBFCombatAttributeSet> CombatAttributes;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UBFBossAttributeSet> BossAttributes;
};
