#pragma once

#include "BFCameraViews.h"
#include "BFTuningInput.h"
#include "BFTuningSession.h"
#include "Subsystems/WorldSubsystem.h"
#include "BFTuningSubsystem.generated.h"

class FBFTuningKeys;
class FBFTuningPanel;
class UBFBossAttackDefinition;

UCLASS()
class BOSSFIGHTTUNING_API UBFTuningSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickableWhenPaused() const override { return true; }
	virtual TStatId GetStatId() const override;

	void SetOpen(bool bNewOpen);
	bool IsOpen() const { return bOpen; }
	void SetPanelInControl(bool bNewInControl);
	bool IsPanelInControl() const { return bPanelInControl; }
	bool HandleKeyDown(const FKey& Key);

	FBFTuningSession& GetSession() { return Session; }
	// Collected when it is first needed: a game that never opens the panel does not pay for it.
	const TArray<FBFTuningEntry>& GetEntries();
	const FBFTuningEntry* FindEntry(const FString& Id);
	const TArray<TWeakObjectPtr<const UBFBossAttackDefinition>>& GetAttacks();

	FBFCameraViews& GetCameraViews() { return CameraViews; }

	const TArray<FString>& GetPins();
	bool IsPinned(const FString& Id);
	void SetPinned(const FString& Id, bool bPinned);

	// The JSON goes to the clipboard and to a file in Saved/Tuning. The result is a line for the panel.
	FString Export(const FString& Memo);

	// The world of a console command. A script in the editor calls the console with the editor's world. Null without a running game.
	static UWorld* FindGameWorld(UWorld* World);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	bool IsGameInFront() const;
	void HandleValueChanged(const FBFTuningEntry& Entry);
	void ApplyChanges();
	void CollectEntries();

	bool bOpen = false;
	bool bPanelInControl = false;
	bool bCollected = false;
	FBFTuningInput Input;
	FBFTuningSession Session;
	FBFCameraViews CameraViews;
	TArray<FBFTuningEntry> Entries;
	// An asset that only a cue uses would be unloaded with its tuned values.
	UPROPERTY()
	TArray<TObjectPtr<UObject>> HeldAssets;
	TArray<TWeakObjectPtr<const UBFBossAttackDefinition>> Attacks;
	TArray<FBFTuningEntry> ToApply;
	TOptional<TArray<FString>> Pins;
	TSharedPtr<FBFTuningKeys> Keys;
	TSharedPtr<FBFTuningPanel> Panel;
};
