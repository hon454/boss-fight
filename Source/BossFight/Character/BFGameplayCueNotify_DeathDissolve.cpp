#include "Character/BFGameplayCueNotify_DeathDissolve.h"

#include "BossFight.h"
#include "Components/AudioComponent.h"
#include "Components/DecalComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

ABFGameplayCueNotify_DeathDissolve::ABFGameplayCueNotify_DeathDissolve(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PostUpdateWork;
	bAutoDestroyOnRemove = true;
}

bool ABFGameplayCueNotify_DeathDissolve::OnActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	if (!MyTarget || DissolveAmountParameter.IsNone())
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFDeathDissolve skipped target=%s parameter=%s"), *GetNameSafe(MyTarget), *DissolveAmountParameter.ToString());
		return false;
	}

	RestoreTarget();
	DissolvedActor = MyTarget;
	DurationSeconds = FMath::Max(Parameters.RawMagnitude, 0.f);
	StartTime = GetWorldSeconds();
	bFinished = false;
	SwapMaterials(*MyTarget);
	for (UDecalComponent* Decal : TInlineComponentArray<UDecalComponent*>(MyTarget))
	{
		FadedDecals.Add({ Decal, Decal->DecalColor });
	}

	const ACharacter* Character = Cast<ACharacter>(MyTarget);
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	if (AshSystem && Body)
	{
		AshComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(AshSystem, Body, NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
			EAttachLocation::SnapToTarget, false, true, ENCPoolMethod::None, true);
	}
	if (AshSound && Body)
	{
		AshSoundComponent = UGameplayStatics::SpawnSoundAttached(AshSound, Body);
	}

	UE_LOG(LogBossFight, Log, TEXT("BFDeathDissolve begin target=%s seconds=%.4f slots=%d skipped=%d ash=%s sound=%s time=%.4f frame=%llu"), *GetNameSafe(MyTarget), DurationSeconds,
		SwappedSlots.Num(), SkippedSlots, *GetNameSafe(AshComponent.Get()), *GetNameSafe(AshSoundComponent.IsValid() ? AshSound.Get() : nullptr), StartTime, GFrameCounter);

	if (DurationSeconds <= UE_KINDA_SMALL_NUMBER)
	{
		FinishDissolve();
	}
	else
	{
		SetDissolveAmount(0.f);
		SetActorTickEnabled(true);
	}
	return true;
}

bool ABFGameplayCueNotify_DeathDissolve::OnRemove_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters)
{
	RestoreTarget();
	return true;
}

void ABFGameplayCueNotify_DeathDissolve::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!DissolvedActor.IsValid())
	{
		SetActorTickEnabled(false);
		return;
	}
	const double Elapsed = GetWorldSeconds() - StartTime;
	if (Elapsed >= DurationSeconds)
	{
		FinishDissolve();
		return;
	}
	SetDissolveAmount(static_cast<float>(Elapsed / DurationSeconds));
}

void ABFGameplayCueNotify_DeathDissolve::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RestoreTarget();
	Super::EndPlay(EndPlayReason);
}

bool ABFGameplayCueNotify_DeathDissolve::Recycle()
{
	RestoreTarget();
	return Super::Recycle();
}

double ABFGameplayCueNotify_DeathDissolve::GetWorldSeconds() const
{
	const UWorld* World = GetWorld();
	return World ? World->GetTimeSeconds() : 0.0;
}

UMaterialInterface* ABFGameplayCueNotify_DeathDissolve::FindDissolveMaterial(UMaterialInterface* Material) const
{
	if (const TObjectPtr<UMaterialInterface>* Mapped = DissolveMaterials.Find(Material))
	{
		return *Mapped;
	}
	float Amount = 0.f;
	return Material && Material->GetScalarParameterValue(FMaterialParameterInfo(DissolveAmountParameter), Amount) ? Material : nullptr;
}

void ABFGameplayCueNotify_DeathDissolve::SwapMaterials(AActor& Target)
{
	SwappedSlots.Reset();
	SkippedSlots = 0;
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(&Target);
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		for (int32 Index = 0; Index < Mesh->GetNumMaterials(); ++Index)
		{
			UMaterialInterface* Current = Mesh->GetMaterial(Index);
			UMaterialInterface* Dissolve = FindDissolveMaterial(Current);
			if (!Dissolve)
			{
				++SkippedSlots;
				UE_LOG(LogBossFight, Warning, TEXT("BFDeathDissolve slot has no dissolve material target=%s component=%s index=%d material=%s"), *Target.GetName(), *Mesh->GetName(), Index,
					*GetNameSafe(Current));
				continue;
			}
			FSwappedSlot& Slot = SwappedSlots.AddDefaulted_GetRef();
			Slot.Component = Mesh;
			Slot.Index = Index;
			Slot.OriginalOverride = Mesh->OverrideMaterials.IsValidIndex(Index) ? Mesh->OverrideMaterials[Index].Get() : nullptr;
			Slot.Dissolve = Mesh->CreateDynamicMaterialInstance(Index, Dissolve);
			UE_LOG(LogBossFight, Log, TEXT("BFDeathDissolve slot swapped component=%s index=%d original=%s dissolve=%s"), *Mesh->GetName(), Index, *GetNameSafe(Current), *GetNameSafe(Dissolve));
		}
	}
}

void ABFGameplayCueNotify_DeathDissolve::SetDissolveAmount(float Amount)
{
	for (const FSwappedSlot& Slot : SwappedSlots)
	{
		if (UMaterialInstanceDynamic* Dissolve = Slot.Dissolve.Get())
		{
			Dissolve->SetScalarParameterValue(DissolveAmountParameter, Amount);
		}
	}
	for (const FFadedDecal& Faded : FadedDecals)
	{
		if (UDecalComponent* Decal = Faded.Component.Get())
		{
			Decal->SetDecalColor(Faded.OriginalColor.CopyWithNewOpacity(Faded.OriginalColor.A * (1.f - Amount)));
		}
	}
}

void ABFGameplayCueNotify_DeathDissolve::FinishDissolve()
{
	SetActorTickEnabled(false);
	if (bFinished)
	{
		return;
	}
	bFinished = true;
	SetDissolveAmount(1.f);
	if (UNiagaraComponent* Ash = AshComponent.Get())
	{
		Ash->Deactivate();
	}
	const double Now = GetWorldSeconds();
	UE_LOG(LogBossFight, Log, TEXT("BFDeathDissolve end target=%s elapsed=%.4f seconds=%.4f slots=%d time=%.4f frame=%llu"), *GetNameSafe(DissolvedActor.Get()), Now - StartTime, DurationSeconds,
		SwappedSlots.Num(), Now, GFrameCounter);
}

void ABFGameplayCueNotify_DeathDissolve::RestoreTarget()
{
	SetActorTickEnabled(false);
	int32 Restored = 0;
	for (const FSwappedSlot& Slot : SwappedSlots)
	{
		if (UMeshComponent* Mesh = Slot.Component.Get())
		{
			Mesh->SetMaterial(Slot.Index, Slot.OriginalOverride.Get());
			UE_LOG(LogBossFight, Log, TEXT("BFDeathDissolve slot restored component=%s index=%d material=%s"), *Mesh->GetName(), Slot.Index, *GetNameSafe(Mesh->GetMaterial(Slot.Index)));
			++Restored;
		}
	}
	for (const FFadedDecal& Faded : FadedDecals)
	{
		if (UDecalComponent* Decal = Faded.Component.Get())
		{
			Decal->SetDecalColor(Faded.OriginalColor);
		}
	}
	const bool bHadAsh = AshComponent.IsValid();
	if (UNiagaraComponent* Ash = AshComponent.Get())
	{
		Ash->DeactivateImmediate();
		Ash->DestroyComponent();
	}
	if (UAudioComponent* Sound = AshSoundComponent.Get())
	{
		Sound->Stop();
	}
	if (Restored > 0 || bHadAsh)
	{
		UE_LOG(LogBossFight, Log, TEXT("BFDeathDissolve restored target=%s slots=%d ash_destroyed=%d time=%.4f frame=%llu"), *GetNameSafe(DissolvedActor.Get()), Restored, bHadAsh ? 1 : 0,
			GetWorldSeconds(), GFrameCounter);
	}
	SwappedSlots.Reset();
	FadedDecals.Reset();
	AshComponent.Reset();
	AshSoundComponent.Reset();
	DissolvedActor.Reset();
	SkippedSlots = 0;
	bFinished = false;
}
