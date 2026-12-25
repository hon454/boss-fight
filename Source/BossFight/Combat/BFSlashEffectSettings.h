#pragma once

#include "Combat/BFSlashEffectRules.h"
#include "Engine/DataAsset.h"
#include "BFSlashEffectSettings.generated.h"

class UNiagaraSystem;

USTRUCT(BlueprintType)
struct FBFSlashEffects
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit")
	TObjectPtr<UNiagaraSystem> HitSystem;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit")
	FLinearColor HitColor = FLinearColor::White;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = 0.0, Units = "Multiplier"))
	float HitSize = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit", meta = (ClampMin = 0.0, Units = "Multiplier"))
	float HitLifetime = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blood")
	TObjectPtr<UNiagaraSystem> BloodSystem;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blood", meta = (ClampMin = 0.0, Units = "Multiplier"))
	float BloodScale = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Blood")
	int32 BloodSortPriority = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Placement")
	FBFSlashPlacement Placement;
};

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFSlashEffectSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	const FBFSlashEffects& SelectEffects(const AActor* Target) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effects")
	FBFSlashEffects BossEffects;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Effects")
	FBFSlashEffects PlayerEffects;
};
