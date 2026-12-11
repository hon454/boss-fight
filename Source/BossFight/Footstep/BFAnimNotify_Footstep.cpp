#include "Footstep/BFAnimNotify_Footstep.h"

#include "AbilitySystem/BFAbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "BossFight.h"
#include "Components/SkeletalMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "Footstep/BFFootstepComponent.h"
#include "Footstep/BFFootstepSettings.h"
#include "GameplayCueManager.h"
#include "HAL/IConsoleManager.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

namespace BFFootstepDebug
{
	TAutoConsoleVariable<bool> CVarTrace(TEXT("BF.Footstep.Trace"), false, TEXT("Draws the footstep traces. Red is a miss and green is a hit."));
	constexpr float DrawSeconds = 2.f;
}

void UBFAnimNotify_Footstep::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	UWorld* World = MeshComp ? MeshComp->GetWorld() : nullptr;
	AActor* Owner = MeshComp ? MeshComp->GetOwner() : nullptr;
	if (!World || !World->IsGameWorld() || !Owner)
	{
		return;
	}

	UBFFootstepComponent* Footstep = Owner->FindComponentByClass<UBFFootstepComponent>();
	const UBFAbilitySystemComponent* AbilitySystem = Cast<UBFAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner));
	if (!Footstep || !Footstep->Settings || !AbilitySystem || !CueTag.IsValid())
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFFootstep skipped owner=%s component=%s asc=%s cue=%s"), *GetNameSafe(Owner), *GetNameSafe(Footstep), *GetNameSafe(AbilitySystem),
			*CueTag.ToString());
		return;
	}
	if (!Footstep->TryAcceptStep(Foot))
	{
		return;
	}

	const double Now = World->GetTimeSeconds();
	const FVector Start = MeshComp->GetSocketLocation(TraceBone);
	const FVector End = Start - FVector(0.f, 0.f, Footstep->Settings->TraceLength);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(BFFootstep), false, Owner);
	Params.bReturnPhysicalMaterial = true;
	FHitResult Hit;
	const bool bHit = World->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);

	if (BFFootstepDebug::CVarTrace.GetValueOnGameThread())
	{
		DrawDebugLine(World, Start, bHit ? Hit.ImpactPoint : End, bHit ? FColor::Green : FColor::Red, false, BFFootstepDebug::DrawSeconds);
	}

	if (!bHit)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFFootstep miss time=%.4f foot=%s strength=%s bone=%s start=%s"), Now, *UEnum::GetValueAsString(Foot), *UEnum::GetValueAsString(Strength),
			*TraceBone.ToString(), *Start.ToString());
		return;
	}

	const EPhysicalSurface Surface = UPhysicalMaterial::DetermineSurfaceType(Hit.PhysMaterial.Get());
	UE_LOG(LogBossFight, Log, TEXT("BFFootstep step time=%.4f foot=%s strength=%s surface=%d physmat=%s hit=%s"), Now, *UEnum::GetValueAsString(Foot),
		*UEnum::GetValueAsString(Strength), static_cast<int32>(Surface), *GetNameSafe(Hit.PhysMaterial.Get()), *Hit.ImpactPoint.ToString());

	FGameplayCueParameters CueParameters;
	CueParameters.Location = Hit.ImpactPoint;
	CueParameters.Normal = Hit.ImpactNormal;
	CueParameters.PhysicalMaterial = Hit.PhysMaterial;
	CueParameters.RawMagnitude = static_cast<float>(Strength);
	CueParameters.Instigator = Owner;
	CueParameters.EffectCauser = Owner;
	AbilitySystem->ExecuteGameplayCueLocal(CueTag, CueParameters);
}

FString UBFAnimNotify_Footstep::GetNotifyName_Implementation() const
{
	return FString::Printf(TEXT("Footstep %s %s"), Foot == EBFFoot::Left ? TEXT("L") : TEXT("R"), *StaticEnum<EBFFootstepStrength>()->GetNameStringByValue(static_cast<int64>(Strength)));
}
