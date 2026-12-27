#pragma once

#include "BFTuningCatalog.h"
#include "SlateIMWidgetBase.h"

class SWidget;
class UBFBossAttackDefinition;
class UBFCheatSubsystem;
class UBFTuningSubsystem;
template <typename ItemType> class SListView;

// The small window with the pinned values and the cheats, and the search window over all values.
class FBFTuningPanel : public FSlateIMWidgetBase
{
public:
	explicit FBFTuningPanel(UBFTuningSubsystem& InTuning);

	bool IsSearchOpen() const { return bSearchOpen; }
	void CloseSearch() { bSearchOpen = false; }
	// The values were collected again: what stands for the old ones is made anew.
	void ForgetEntries();

protected:
	virtual void DrawWidget(float DeltaTime) override;

private:
	// An empty entry is the head of an asset.
	struct FLine
	{
		FString Head;
		FBFTuningEntry Entry;
	};
	using FLinePtr = TSharedPtr<FLine>;

	void DrawSmallWindow(UBFTuningSubsystem& Tuning);
	void DrawHeader(UBFTuningSubsystem& Tuning);
	void DrawSound();
	void DrawCameraView(UBFTuningSubsystem& Tuning);
	void DrawPins(UBFTuningSubsystem& Tuning);
	void DrawPin(UBFTuningSubsystem& Tuning, const FString& PinId);
	void DrawCheats(UBFCheatSubsystem& Cheats);
	void DrawAttack(UBFTuningSubsystem& Tuning, UBFCheatSubsystem& Cheats);
	void DrawSearchWindow(UBFTuningSubsystem& Tuning, float Width);
	TSharedRef<SWidget> MakeCategories();
	void UpdateLines(UBFTuningSubsystem& Tuning);
	void DrawControl(const FString& Key, TFunctionRef<TSharedRef<SWidget>()> Make);
	const UBFBossAttackDefinition* GetChosenAttack(UBFTuningSubsystem& Tuning) const;

	TWeakObjectPtr<UBFTuningSubsystem> Owner;
	TMap<FString, TSharedRef<SWidget>> Controls;
	TArray<FLinePtr> Lines;
	TSharedPtr<SListView<FLinePtr>> List;
	TSharedPtr<SWidget> Categories;
	FString LinesKey;
	FString Search;
	FString Memo;
	FString Message;
	TOptional<EBFTuningCategory> Category;
	int32 ChosenAttack = 0;
	int32 ValueLineCount = 0;
	float RowValueWidth = 0.f;
	bool bSearchOpen = false;
	bool bChangedOnly = false;
	bool bCheatsOpen = false;
};
