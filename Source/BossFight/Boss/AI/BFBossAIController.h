#pragma once

#include "AIController.h"
#include "BFBossAIController.generated.h"

class UStateTreeAIComponent;

// Runs the boss StateTree. The tree asset and whether it starts on BeginPlay belong to the boss character.
UCLASS()
class BOSSFIGHT_API ABFBossAIController : public AAIController
{
	GENERATED_BODY()

public:
	ABFBossAIController(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	UStateTreeAIComponent* GetStateTreeAI() const { return StateTreeAI; }

protected:
	virtual void OnPossess(APawn* InPawn) override;

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boss", meta = (AllowPrivateAccess = true))
	TObjectPtr<UStateTreeAIComponent> StateTreeAI;
};
