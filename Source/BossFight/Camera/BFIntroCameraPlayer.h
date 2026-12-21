#pragma once

#include "UObject/Object.h"
#include "BFIntroCameraPlayer.generated.h"

class ALevelSequenceActor;
class APlayerController;
class ULevelSequence;

// Shows a level sequence instead of the game camera, and darkens the screen. Stop gives the view back to the game camera. The code
// around it knows neither the sequencer nor the camera plugin.
UCLASS()
class BOSSFIGHT_API UBFIntroCameraPlayer : public UObject
{
	GENERATED_BODY()

public:
	// The seconds of the mark on the sequence, counted from its start.
	static TOptional<float> FindMarkSeconds(const ULevelSequence& Sequence, const FString& Mark);
	static float GetLengthSeconds(const ULevelSequence& Sequence);

	// Plays the sequence with its cameras placed from Origin, from FromSeconds on. At its end it stands still on its last frame until Stop.
	bool Play(UWorld& World, ULevelSequence& Sequence, AActor& Origin, float FromSeconds);
	void Stop();
	bool IsActive() const;
	// The seconds of the sequence that show now.
	float GetSeconds() const;

	// 0 shows the game, 1 is black. Widgets are not darkened.
	static void SetDarkness(APlayerController& PlayerController, float Darkness);

private:
	UPROPERTY()
	TObjectPtr<ALevelSequenceActor> SequenceActor;
};
