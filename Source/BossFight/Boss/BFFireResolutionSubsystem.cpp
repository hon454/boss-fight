#include "Boss/BFFireResolutionSubsystem.h"

#include "BossFight.h"
#include "Boss/BFFireResolutionRules.h"
#include "Engine/World.h"
#include "FXSystemComponent.h"
#include "HAL/IConsoleManager.h"
#include "NiagaraComponent.h"
#include "NiagaraEmitterInstance.h"
#include "NiagaraSystemInstance.h"
#include "NiagaraSystemInstanceController.h"

namespace
{
	const TCHAR* const ResolutionVariable = TEXT("r.SeparateTranslucencyScreenPercentage");
	// The engine keeps the edges of what stands before the fire at this value only (r.SeparateTranslucencyUpsampleMode).
	constexpr float HalfPercentage = 50.f;

	bool DoesEffectBurn(const UFXSystemComponent& Effect)
	{
		if (!Effect.IsActive())
		{
			return false;
		}
		const UNiagaraComponent* Niagara = Cast<UNiagaraComponent>(&Effect);
		const FNiagaraSystemInstanceControllerConstPtr Controller = Niagara ? Niagara->GetSystemInstanceController() : nullptr;
		const FNiagaraSystemInstance* System = Controller ? Controller->GetSystemInstance_Unsafe() : nullptr;
		if (!System)
		{
			return true;
		}
		TArray<FBFFireEmitterState, TInlineAllocator<16>> States;
		for (const FNiagaraEmitterInstanceRef& Emitter : System->GetEmitters())
		{
			FBFFireEmitterState& State = States.AddDefaulted_GetRef();
			State.bComplete = Emitter->IsComplete();
			Emitter->ForEachEnabledRenderer([&State](const UNiagaraRendererProperties* Renderer) { State.bDrawnAtThisResolution |= BFFireResolutionRules::IsDrawnAtThisResolution(*Renderer); });
		}
		return BFFireResolutionRules::IsFireLeft(States);
	}
}

bool UBFFireResolutionSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UBFFireResolutionSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TickedHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &ThisClass::HandleWorldTicked);
}

void UBFFireResolutionSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldPostActorTick.Remove(TickedHandle);
	Fires.Empty();
	SetHalved(false);
	Super::Deinitialize();
}

void UBFFireResolutionSubsystem::BeginFire(const FGameplayTag& Cue, const UObject& Source, TConstArrayView<TObjectPtr<UFXSystemComponent>> Effects)
{
	if (!Cues.Contains(Cue))
	{
		return;
	}
	FFire& Fire = Fires.AddDefaulted_GetRef();
	Fire.Source = &Source;
	for (UFXSystemComponent* Effect : Effects)
	{
		Fire.Effects.Add(Effect);
	}
	SetHalved(true);
}

void UBFFireResolutionSubsystem::EndFire(const UObject& Source)
{
	for (FFire& Fire : Fires)
	{
		if (Fire.Source == &Source)
		{
			Fire.Source.Reset();
		}
	}
}

void UBFFireResolutionSubsystem::HandleWorldTicked(UWorld* World, ELevelTick TickType, float DeltaTime)
{
	if (World != GetWorld() || Fires.IsEmpty())
	{
		return;
	}
	Fires.RemoveAll([](const FFire& Fire) { return !Fire.Burns(); });
	SetHalved(!Fires.IsEmpty());
}

bool UBFFireResolutionSubsystem::FFire::Burns() const
{
	return Source.IsValid() || Effects.ContainsByPredicate([](const TWeakObjectPtr<UFXSystemComponent>& Effect) { return Effect.IsValid() && DoesEffectBurn(*Effect); });
}

void UBFFireResolutionSubsystem::SetHalved(bool bInHalved)
{
	IConsoleVariable* Variable = bInHalved != bHalved ? IConsoleManager::Get().FindConsoleVariable(ResolutionVariable) : nullptr;
	if (!Variable)
	{
		return;
	}
	bHalved = bInHalved;
	if (bHalved)
	{
		Variable->Set(HalfPercentage, ECVF_SetByCode);
	}
	else
	{
		Variable->Unset(ECVF_SetByCode);
	}
	UE_LOG(LogBossFight, Log, TEXT("BFFireResolution halved=%d percentage=%.0f time=%.4f frame=%llu"), bHalved, Variable->GetFloat(), GetWorld()->GetTimeSeconds(), GFrameCounter);
}
