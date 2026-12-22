#pragma once

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "BFBossIntroSettings.generated.h"

class ULevelSequence;

// Where both eyeballs turn while the sleeping boss has its eyes open: they dart there and stay until the next look.
USTRUCT(BlueprintType)
struct BOSSFIGHT_API FBFIntroEyeLook
{
	GENERATED_BODY()

	// Counted from the mark EyesOpen. Below zero is behind the shut lids.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro", meta = (Units = "s"))
	float Seconds = 0.f;

	// In the eye bone's own space, on top of the clip. The same for both eyes.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro")
	FRotator Rotation = FRotator::ZeroRotator;
};

// An effect of the take: a GameplayCue that is active from its time until the player has the view back.
USTRUCT(BlueprintType)
struct BOSSFIGHT_API FBFIntroCue
{
	GENERATED_BODY()

	// Counted from the start of the sequence.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro", meta = (ClampMin = 0.0, Units = "s"))
	float Seconds = 0.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro", meta = (Categories = "GameplayCue"))
	FGameplayTag Cue;

	// The cue stays where this point of the boss's body is at that time.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro")
	FName Bone;

	// In the bone's own space.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro", meta = (Units = "cm"))
	FVector Offset = FVector::ZeroVector;

	// On the floor under that point instead.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro")
	bool bOnFloor = false;
};

// One way to film the intro. The sequence holds the cameras, the camera cuts and the marks:
// Wake, where the boss wakes. EyeCut, where the cut to its eye begins: a boss that was hit starts there. EyesOpen, where its eyes open
// while it still sleeps. FullSpeed, where the awakening goes back to its own speed. Only Wake must be there.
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

	// The speed of the awakening from the mark Wake to the mark FullSpeed.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro", meta = (ClampMin = 0.1))
	float AwakenPlayRate = 1.f;

	// In the order of their times.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro", meta = (TitleProperty = "Seconds"))
	TArray<FBFIntroEyeLook> EyeLooks;

	// In the order of their times.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Intro", meta = (TitleProperty = "Cue"))
	TArray<FBFIntroCue> Cues;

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

	// The time the eyelids take from shut to open.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Eyes", meta = (ClampMin = 0.0, Units = "s"))
	float EyesOpenSeconds = 0.15f;

	// The time the eyeballs take from one look to the next.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Eyes", meta = (ClampMin = 0.0, Units = "s"))
	float EyeDartSeconds = 0.07f;

	// The fight lights up at this time of the awakening's montage, whatever the intro showed of it. The boss plays the rest in the fight.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fade", meta = (ClampMin = 0.0, Units = "s"))
	float ResumeAwakenAtSeconds = 7.5f;

	// The time of each fade: to black at the start and at the end, and back from black.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fade", meta = (ClampMin = 0.0, Units = "s"))
	float FadeSeconds = 0.4f;

	// The screen stays black this long at the end, while the game camera and the bodies come to rest.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fade", meta = (ClampMin = 0.0, Units = "s"))
	float BlackSeconds = 0.5f;

	// The fight starts at the latest after this much black, even if the boss is not awakening by then.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Fade", meta = (ClampMin = 0.0, Units = "s"))
	float MaxBlackSeconds = 1.5f;
};
