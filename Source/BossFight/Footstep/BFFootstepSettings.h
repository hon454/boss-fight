#pragma once

#include "Chaos/ChaosEngineInterface.h"
#include "Engine/DataAsset.h"
#include "Footstep/BFFootstepTypes.h"
#include "BFFootstepSettings.generated.h"

class UNiagaraDataChannelAsset;
class USoundAttenuation;
class USoundBase;
class USoundConcurrency;
class USoundWave;

USTRUCT(BlueprintType)
struct FBFFootstepDust
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dust", meta = (ClampMin = 0, ClampMax = 64))
	int32 DustCount = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dust", meta = (ClampMin = 0, ClampMax = 200))
	int32 DebrisCount = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dust", meta = (ClampMin = 0.0, ClampMax = 10.0))
	float SizeScale = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dust", meta = (ClampMin = 0.0, ClampMax = 10.0))
	float SpeedScale = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dust")
	FLinearColor Color = FLinearColor(0.5f, 0.5f, 0.5f, 0.5f);
};

USTRUCT(BlueprintType)
struct FBFFootstepCell
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Footstep")
	TEnumAsByte<EPhysicalSurface> Surface = SurfaceType_Default;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Footstep")
	EBFFootstepStrength Strength = EBFFootstepStrength::Medium;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Footstep")
	TArray<TObjectPtr<USoundWave>> Sounds;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Footstep")
	FBFFootstepDust Dust;
};

USTRUCT(BlueprintType)
struct FBFFootstepArmorCell
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Footstep")
	EBFFootstepStrength Strength = EBFFootstepStrength::Medium;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Footstep")
	TArray<TObjectPtr<USoundWave>> Sounds;
};

UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFFootstepSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trace", meta = (ClampMin = 1.0, ClampMax = 200.0, Units = "cm"))
	float TraceLength = 30.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Trace", meta = (ClampMin = 0.0, ClampMax = 1.0, ForceUnits = "s"))
	float MinFootIntervalSeconds = 0.15f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cells")
	TArray<FBFFootstepCell> Cells;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Cells")
	TArray<FBFFootstepArmorCell> ArmorCells;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundBase> Sound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundAttenuation> Attenuation;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound")
	TObjectPtr<USoundConcurrency> Concurrency;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = -60.0, ClampMax = 12.0, Units = "dB"))
	float FootVolumeDb = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = -60.0, ClampMax = 12.0, Units = "dB"))
	float ArmorVolumeDb = -6.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = 0.0, ClampMax = 12.0, Units = "dB"))
	float VolumeJitterDb = 2.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Sound", meta = (ClampMin = 0.0, ClampMax = 0.5))
	float PitchJitter = 0.05f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Dust")
	TObjectPtr<UNiagaraDataChannelAsset> DustChannel;
};
