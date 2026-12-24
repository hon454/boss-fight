#pragma once

#if WITH_EDITORONLY_DATA

#include "Combat/BFHitGrade.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BFTestTuningAsset.generated.h"

USTRUCT()
struct FBFTestTuningPart
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Test", meta = (ClampMin = 0.0, Units = "cm"))
	float Radius = 10.f;

	UPROPERTY(EditAnywhere, Category = "Test")
	FName Bone = TEXT("Head");
};

// One property of each kind. The panel's code names none of them.
UCLASS(NotBlueprintable, HideDropdown)
class UBFTestTuningAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Test", meta = (ClampMin = 0.0, ClampMax = 1.0, Units = "s"))
	float Seconds = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Test", meta = (ClampMin = 1))
	int32 Count = 4;

	UPROPERTY(EditAnywhere, Category = "Test")
	bool bEnabled = false;

	UPROPERTY(EditAnywhere, Category = "Test")
	EBFHitGrade Grade = EBFHitGrade::Stagger;

	UPROPERTY(EditAnywhere, Category = "Test")
	FVector Offset = FVector(1.0, 2.0, 3.0);

	UPROPERTY(EditAnywhere, Category = "Test")
	FLinearColor Color = FLinearColor(0.1f, 0.2f, 0.3f, 1.f);

	UPROPERTY(EditAnywhere, Category = "Test")
	FBFTestTuningPart Part;

	UPROPERTY(EditAnywhere, Category = "Test")
	TArray<FBFTestTuningPart> Parts = { FBFTestTuningPart(), FBFTestTuningPart() };

	UPROPERTY(EditAnywhere, Category = "Test", meta = (ClampMin = 0.0))
	TMap<EBFHitGrade, float> ByGrade = { { EBFHitGrade::Stagger, 1.f }, { EBFHitGrade::Faceplant, 2.f } };

	UPROPERTY(EditAnywhere, Category = "Test")
	FText Words = FText::FromString(TEXT("words"));

	UPROPERTY(EditAnywhere, Category = "Test")
	FGameplayTag Tag;

	UPROPERTY(EditAnywhere, Category = "Test")
	TObjectPtr<UObject> Reference;

	UPROPERTY()
	float NotEditable = 1.f;
};

#endif
