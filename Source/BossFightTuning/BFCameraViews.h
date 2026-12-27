#pragma once

#include "BFTuningSession.h"

// The views that are compared for the field of view of the game (Q-111).
enum class EBFCameraView : uint8
{
	// The rigs as they are saved: 90 degrees.
	Original,
	Narrow,
	// Farther back, so the player is as large as in the original.
	NarrowBack
};

struct FBFCameraViewValues
{
	double FieldOfView = 0.0;
	double BoomX = 0.0;
};

namespace BFCameraViewRules
{
	BOSSFIGHTTUNING_API TOptional<EBFCameraView> FindView(const FString& Name);
	BOSSFIGHTTUNING_API FBFCameraViewValues GetValues(EBFCameraView View, const FBFCameraViewValues& Original);
}

// Moves the free and the lock-on rig from one view to another. The session of the panel holds the changes, so they are never saved and end with the world.
class FBFCameraViews
{
public:
	void SetEntries(const TArray<FBFTuningEntry>& Entries);
	bool HasRigs() const { return !Rigs.IsEmpty(); }
	bool Choose(FBFTuningSession& Session, EBFCameraView View);
	void Tick(FBFTuningSession& Session, float DeltaSeconds);
	// Nothing while the values are those of no view.
	TOptional<EBFCameraView> GetChosen(const FBFTuningSession& Session) const;

private:
	struct FRig
	{
		FBFTuningEntry FieldOfView;
		FBFTuningEntry BoomX;
	};

	struct FMove
	{
		FBFTuningEntry Entry;
		double From = 0.0;
		double To = 0.0;
		double Last = 0.0;
	};

	static FBFCameraViewValues GetOriginal(const FBFTuningSession& Session, const FRig& Rig);

	TArray<FRig> Rigs;
	TArray<FMove> Moves;
	EBFCameraView Target = EBFCameraView::Original;
	float Elapsed = 0.f;
};
