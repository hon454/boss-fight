#include "Character/BFBossCharacter.h"

#include "AbilitySystem/BFBossAttributeSet.h"
#include "AbilitySystem/BFCombatAttributeSet.h"

ABFBossCharacter::ABFBossCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	CombatAttributes = CreateDefaultSubobject<UBFCombatAttributeSet>(TEXT("CombatAttributes"));
	BossAttributes = CreateDefaultSubobject<UBFBossAttributeSet>(TEXT("BossAttributes"));
}
