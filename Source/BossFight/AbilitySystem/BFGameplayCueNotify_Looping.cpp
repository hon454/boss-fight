#include "AbilitySystem/BFGameplayCueNotify_Looping.h"

#include "Boss/BFBossProjectileRules.h"
#include "Boss/BFFireResolutionSubsystem.h"
#include "Boss/BFFloorMarkSettings.h"
#include "Boss/BFFloorMarkSubsystem.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "NiagaraComponent.h"

bool ABFGameplayCueNotify_Looping::WhileActive_Implementation(AActor* Target, const FGameplayCueParameters& Parameters)
{
	// The manager uses the actors of its cues again.
	bSkipRemovalEffects = false;
	const bool bResult = Super::WhileActive_Implementation(Target, Parameters);
	const TArray<TObjectPtr<UFXSystemComponent>>& Components = LoopingSpawnResults.FxSystemComponents;
	for (int32 Index = 0; Index < Components.Num(); ++Index)
	{
		UFXSystemComponent* Component = Components[Index];
		if (Component && bSetRelativeTransform)
		{
			const FVector Middle = RelativeRotation.Vector();
			const FVector Line = BFBossProjectileRules::FanDirection(Middle, FanSide, FanDegrees, Index, Components.Num());
			Component->SetRelativeLocationAndRotation(RelativeLocation, FQuat::FindBetweenNormals(Middle, Line) * RelativeRotation.Quaternion());
		}
		if (UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(Component))
		{
			for (const TPair<FName, float>& Parameter : NiagaraFloatParameters)
			{
				Niagara->SetVariableFloat(FName(*(TEXT("User.") + Parameter.Key.ToString())), Parameter.Value);
			}
		}
	}
	if (UBFFireResolutionSubsystem* Resolution = UWorld::GetSubsystem<UBFFireResolutionSubsystem>(GetWorld()))
	{
		Resolution->BeginFire(GameplayCueTag, *this, Components);
	}
	UBFFloorMarkSubsystem* Marks = Target && FloorMarks ? UWorld::GetSubsystem<UBFFloorMarkSubsystem>(GetWorld()) : nullptr;
	if (Marks)
	{
		Marks->HandleCue(*FloorMarks, GameplayCueTag, *Target, Parameters);
		Marks->BeginStream(*FloorMarks, GameplayCueTag, *Target, *this, Components);
	}
	if (Target && !StartAheadParameter.IsNone())
	{
		SetStartAhead(*Target, Parameters.RawMagnitude);
		// The notify may come before the target moves in this frame, when it still has the velocity of the frame before.
		// A character may carry a second skeletal mesh, like the boss's floor shadow.
		const ACharacter* Character = Cast<ACharacter>(Target);
		if (USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : Target->FindComponentByClass<USkeletalMeshComponent>())
		{
			const TSharedRef<FDelegateHandle> Handle = MakeShared<FDelegateHandle>();
			*Handle = Mesh->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateWeakLambda(this,
				[this, Mesh, Target, Handle, Seconds = Parameters.RawMagnitude]()
				{
					SetStartAhead(*Target, Seconds);
					// A copy, because this frees the captures.
					const FDelegateHandle Own = *Handle;
					Mesh->UnregisterOnBoneTransformsFinalizedDelegate(Own);
				}));
		}
	}
	return bResult;
}

void ABFGameplayCueNotify_Looping::SetStartAhead(const AActor& Target, float SecondsSinceStart)
{
	const float Ahead = -SecondsSinceStart * static_cast<float>(Target.GetVelocity().Dot(Target.GetActorForwardVector()));
	for (UFXSystemComponent* Component : LoopingSpawnResults.FxSystemComponents)
	{
		if (Component)
		{
			Component->SetFloatParameter(FName(*(TEXT("User.") + StartAheadParameter.ToString())), Ahead);
		}
	}
}

bool ABFGameplayCueNotify_Looping::OnRemove_Implementation(AActor* Target, const FGameplayCueParameters& Parameters)
{
	if (UBFFloorMarkSubsystem* Marks = UWorld::GetSubsystem<UBFFloorMarkSubsystem>(GetWorld()))
	{
		Marks->EndStream(*this);
	}
	if (UBFFireResolutionSubsystem* Resolution = UWorld::GetSubsystem<UBFFireResolutionSubsystem>(GetWorld()))
	{
		Resolution->EndFire(*this);
	}
	// The engine empties the list as it stops the effects.
	if (bParticlesEndAtOnce)
	{
		for (UFXSystemComponent* Component : LoopingSpawnResults.FxSystemComponents)
		{
			if (Component)
			{
				Component->DeactivateImmediate();
			}
		}
	}
	// Without a target the engine ends the looping effects and spawns no removal effects.
	return Super::OnRemove_Implementation(bSkipRemovalEffects ? nullptr : Target, Parameters);
}
