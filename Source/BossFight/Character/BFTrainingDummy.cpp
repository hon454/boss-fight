#include "Character/BFTrainingDummy.h"

#include "AbilitySystem/BFCombatAttributeSet.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"

ABFTrainingDummy::ABFTrainingDummy(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	CombatAttributes = CreateDefaultSubobject<UBFCombatAttributeSet>(TEXT("CombatAttributes"));

	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetCapsuleComponent());
	Body->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	AutoPossessAI = EAutoPossessAI::Disabled;
}
