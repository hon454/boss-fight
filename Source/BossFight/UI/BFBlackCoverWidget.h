#pragma once

#include "Blueprint/UserWidget.h"
#include "UI/BFResultBannerRules.h"
#include "BFBlackCoverWidget.generated.h"

// The black screen a fight opens from (spec Q-075), at the first start of the map and every retry, and a map change closes into (spec Q-104).
// It clears by its own tick, so it also clears under a pause. It takes no input. The widget has no asset: its only child is the black picture.
UCLASS()
class BOSSFIGHT_API UBFBlackCoverWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Black at once, also in the middle of an earlier opening. A timing with no hold and no fade-out shows nothing.
	void Cover(const FBFResultBannerTiming& InTiming);
	// A held cover stays as dark as it is, and goes on when it is let go.
	void SetHeld(bool bInHeld) { bHeld = bInHeld; }
	// One frame counts for a thirtieth of a second at most, so the long frames after a map load leave the fade to be seen.
	void Advance(float DeltaSeconds);

	// Closes from the darkness it has. The owner moves it on, by the real time since this call: a window that is not drawn does not tick its
	// widgets, and the map has to open there too.
	void Close(float CloseSeconds);
	void SetClosingElapsed(double Seconds);

	float GetDarkness() const;

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void Apply();

	FBFResultBannerTiming Timing;
	float ElapsedSeconds = 0.f;
	bool bHeld = false;
	TOptional<float> ClosingFromDarkness;
	float ClosingSeconds = 0.f;
	double ClosingElapsedSeconds = 0.0;
};
