#pragma once

#include "Blueprint/UserWidget.h"
#include "UI/BFResultBannerRules.h"
#include "BFOpeningCoverWidget.generated.h"

// The black screen a fight opens from (spec Q-075): the first start of the map and every retry. It ticks itself, so it also clears under a
// pause, and it takes no input. The widget has no asset: its only child is the black picture.
UCLASS()
class BOSSFIGHT_API UBFOpeningCoverWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Black at once, also in the middle of an earlier opening. A timing with no hold and no fade-out shows nothing.
	void Cover(const FBFResultBannerTiming& InTiming);
	// A held cover stays as dark as it is, and goes on when it is let go.
	void SetHeld(bool bInHeld) { bHeld = bInHeld; }
	// One frame counts for a thirtieth of a second at most, so the long frames after a map load leave the fade to be seen.
	void Advance(float DeltaSeconds);

	float GetDarkness() const { return BFResultBannerRules::GetOpacity(Timing, ElapsedSeconds); }

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	void Apply();

	FBFResultBannerTiming Timing;
	float ElapsedSeconds = 0.f;
	bool bHeld = false;
};
