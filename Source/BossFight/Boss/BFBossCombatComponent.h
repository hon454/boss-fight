#pragma once

#include "Components/ActorComponent.h"
#include "BFBossCombatComponent.generated.h"

class UBFBossAttackDefinition;
class UBFBossCombatSettings;

UCLASS(ClassGroup = Boss, meta = (BlueprintSpawnableComponent))
class BOSSFIGHT_API UBFBossCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Boss")
	AActor* GetTarget() const;
	const UBFBossCombatSettings* GetSettings() const { return Settings; }

	bool StartAttack(const AActor* Target, const UBFBossAttackDefinition* Attack);

	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool IsAttacking() const;
	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool IsDead() const;
	// True from the time the tree leaves its dormant state: the boss has noticed the player. Stays true after death.
	UFUNCTION(BlueprintCallable, Category = "Boss")
	bool IsEngaged() const;

#if !UE_BUILD_SHIPPING
	// For the cheats that stop the tree in the middle of the fight.
	void SetEngagedWithoutTree(bool bEngaged) { bEngagedWithoutTree = bEngaged; }
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Combat")
	TObjectPtr<const UBFBossCombatSettings> Settings;

protected:
	virtual void BeginPlay() override;

private:
	bool bEngagedWithoutTree = false;
};
