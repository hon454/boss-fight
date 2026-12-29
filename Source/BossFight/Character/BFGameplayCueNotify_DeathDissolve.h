#pragma once

#include "GameplayCueNotify_Actor.h"
#include "BFGameplayCueNotify_DeathDissolve.generated.h"

class UAudioComponent;
class UDecalComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UMeshComponent;
class UNiagaraComponent;
class UNiagaraSystem;
class USoundBase;

UCLASS(Abstract)
class BOSSFIGHT_API ABFGameplayCueNotify_DeathDissolve : public AGameplayCueNotify_Actor
{
	GENERATED_BODY()

public:
	ABFGameplayCueNotify_DeathDissolve(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	virtual bool OnActive_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) override;
	virtual bool OnRemove_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual bool Recycle() override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Dissolve")
	TMap<TObjectPtr<UMaterialInterface>, TObjectPtr<UMaterialInterface>> DissolveMaterials;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Dissolve")
	FName DissolveAmountParameter;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Dissolve")
	TObjectPtr<UNiagaraSystem> AshSystem;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Death Dissolve")
	TObjectPtr<USoundBase> AshSound;

private:
	struct FSwappedSlot
	{
		TWeakObjectPtr<UMeshComponent> Component;
		TWeakObjectPtr<UMaterialInterface> OriginalOverride;
		TWeakObjectPtr<UMaterialInstanceDynamic> Dissolve;
		int32 Index = INDEX_NONE;
	};

	struct FFadedDecal
	{
		TWeakObjectPtr<UDecalComponent> Component;
		FLinearColor OriginalColor;
	};

	double GetWorldSeconds() const;
	// A material that can dissolve on its own needs no row in DissolveMaterials.
	UMaterialInterface* FindDissolveMaterial(UMaterialInterface* Material) const;
	void SwapMaterials(AActor& Target);
	void SetDissolveAmount(float Amount);
	void FinishDissolve();
	void RestoreTarget();

	TArray<FSwappedSlot> SwappedSlots;
	// The shade under the feet. It goes with the body.
	TArray<FFadedDecal> FadedDecals;
	TWeakObjectPtr<AActor> DissolvedActor;
	TWeakObjectPtr<UNiagaraComponent> AshComponent;
	TWeakObjectPtr<UAudioComponent> AshSoundComponent;
	double StartTime = 0.0;
	float DurationSeconds = 0.f;
	int32 SkippedSlots = 0;
	bool bFinished = false;
};
