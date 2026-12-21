#pragma once

#include "Engine/DataAsset.h"
#include "BFBossIntroSettings.generated.h"

class ULevelSequence;

// One way to film the intro. The sequence holds the cameras, the camera cuts and the mark Wake, where the boss wakes.
USTRUCT(BlueprintType)
struct BOSSFIGHT_API FBFBossIntroTake
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro")
	FName Name;

	// Its cameras are placed from the boss: the origin is the boss's capsule centre and X is its front.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro")
	TObjectPtr<ULevelSequence> Sequence;

	// The awakening montage jumps from this time to AwakenSkipToSeconds. A camera cut at the same time hides the jump. Equal times jump nowhere.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro", meta = (ClampMin = 0.0, Units = "s"))
	float AwakenSkipFromSeconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro", meta = (ClampMin = 0.0, Units = "s"))
	float AwakenSkipToSeconds = 0.f;

	bool SkipsInAwaken() const { return AwakenSkipToSeconds > AwakenSkipFromSeconds; }
};

// The intro of a boss: the takes it can play and the times of the black screens around them.
UCLASS(BlueprintType, Const)
class BOSSFIGHT_API UBFBossIntroSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	const FBFBossIntroTake* GetActiveTake() const { return Takes.IsValidIndex(ActiveTake) ? &Takes[ActiveTake] : nullptr; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro", meta = (TitleProperty = "Name"))
	TArray<FBFBossIntroTake> Takes;

	// The index in Takes of the take the game plays.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro", meta = (ClampMin = 0))
	int32 ActiveTake = 0;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro")
	bool bHidePlayer = true;

	// The time of each fade: to black at the start and at the end, and back from black.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fade", meta = (ClampMin = 0.0, Units = "s"))
	float FadeSeconds = 0.4f;

	// The screen stays black this long at the end, while the game camera and the bodies come to rest.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fade", meta = (ClampMin = 0.0, Units = "s"))
	float BlackSeconds = 0.5f;

	// The fight starts at the latest after this much black, even if the boss has not reached its fight state.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fade", meta = (ClampMin = 0.0, Units = "s"))
	float MaxBlackSeconds = 1.5f;
};
