#pragma once

#include "Combat/BFFadeRules.h"
#include "Components/ActorComponent.h"
#include "BFBossWoundComponent.generated.h"

class UBFBossWoundSettings;
struct FOnAttributeChangeData;

// Shows the boss's lost HP as wounds on its mesh, and puts its eyes out when it dies.
UCLASS(ClassGroup = Boss)
class BOSSFIGHT_API UBFBossWoundComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFBossWoundComponent();

	// Empty shows no wounds and leaves the eyes as they are.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Wounds")
	TObjectPtr<const UBFBossWoundSettings> Settings;

	void PutOutEyes();
	// The wounds of the HP the boss has now, without the way there, and living eyes.
	void ResetForRetry();

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void OnHPChanged(const FOnAttributeChangeData& Change);
	float FindWounds() const;
	void Write() const;

	FBFFade Wounds;
	FBFFade EyesOut;
};
