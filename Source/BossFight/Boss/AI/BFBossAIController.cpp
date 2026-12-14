#include "Boss/AI/BFBossAIController.h"

#include "Character/BFBossCharacter.h"
#include "Components/StateTreeAIComponent.h"
#include "StateTree.h"

ABFBossAIController::ABFBossAIController(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	StateTreeAI = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("StateTreeAI"));
	StateTreeAI->SetStartLogicAutomatically(false);
	BrainComponent = StateTreeAI;
	// A placed boss is possessed before its BeginPlay grants the attack ability, so the boss starts the tree itself.
	bStartAILogicOnPossess = false;
}

void ABFBossAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	const ABFBossCharacter* Boss = Cast<ABFBossCharacter>(InPawn);
	if (Boss && Boss->AIStateTree)
	{
		StateTreeAI->SetStateTree(Boss->AIStateTree);
	}
}
