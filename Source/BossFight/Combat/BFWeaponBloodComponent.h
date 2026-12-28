#pragma once

#include "Combat/BFFadeRules.h"
#include "Combat/BFWeaponDefinition.h"
#include "Components/ActorComponent.h"
#include "BFWeaponBloodComponent.generated.h"

class USkeletalMeshComponent;

// The blood a blade takes from what it cuts. The weapon's material draws it.
UCLASS(ClassGroup = Combat)
class BOSSFIGHT_API UBFWeaponBloodComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UBFWeaponBloodComponent();

	void SetWeapon(USkeletalMeshComponent* InWeaponMesh, const FBFWeaponBlood& InBlood);
	// Fresh blood, which fades from now on.
	void Bloody();
	void Clean();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

private:
	void Write() const;

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	FBFWeaponBlood Blood;
	FBFFade Amount;
};
