#include "Player/BFPlayerController.h"

#include "BossFight.h"
#include "EnhancedPlayerInput.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/BFHeldKeyInputProcessor.h"
#include "Input/BFHeldKeyRules.h"

ABFPlayerController::ABFPlayerController()
{
	bAutoManageActiveCameraTarget = false;
}

void ABFPlayerController::BeginPlay()
{
	Super::BeginPlay();
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (LocalPlayer && LocalPlayer->GetSlateUser() && FSlateApplication::IsInitialized())
	{
		HeldKeys = MakeShared<FBFHeldKeyInputProcessor>(LocalPlayer->GetSlateUser()->GetUserIndex());
		FSlateApplication::Get().RegisterInputPreProcessor(HeldKeys, 0);
	}
}

void ABFPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HeldKeys && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(HeldKeys);
	}
	HeldKeys.Reset();
	Super::EndPlay(EndPlayReason);
}

// Why not the player input alone (UE 5.9):
// - A paused world drops the trigger state of every action (UEnhancedPlayerInput::PrepareInputDelegatesForEvaluation), so a key still down
//   in the player input starts its action anew when the world runs again.
// - The player input holds stale key states: CommonUI keeps every event from it while the menu takes the input, releases included.
// - After a flush, the next repeat of a held key comes back as a press (UE::Input::bAutoReconcilePressedEventsOnFirstRepeat). The ignored
//   keys of UEnhancedPlayerInput::FlushPressedKeys do not stop it: the flush's own simulated releases go through
//   UEnhancedPlayerInput::InputKey, which takes the keys off the ignored list again. CommonUI flushes once more on the first frame the
//   world runs (its next-tick timer does not run while the world is paused), with the same result.
// So the held keys come from FBFHeldKeyInputProcessor, which sees the raw events, and it drops their repeats until they come back up.
void ABFPlayerController::KeepHeldButtonsInert()
{
	const UEnhancedPlayerInput* Input = Cast<UEnhancedPlayerInput>(PlayerInput);
	if (!HeldKeys || !Input)
	{
		UE_LOG(LogBossFight, Warning, TEXT("BFHeldKeys %s cannot keep the held buttons inert keys=%d input=%s"), *GetName(), HeldKeys ? 1 : 0, *GetNameSafe(PlayerInput));
		FlushPressedKeys();
		return;
	}
	const TArray<FKey> ButtonKeys = BFHeldKeyRules::FindButtonKeys(Input->GetEnhancedActionMappingsView());
	HeldKeys->GetKeys().KeepHeldInert(ButtonKeys);
	FlushPressedKeys();
	UE_LOG(LogBossFight, Log, TEXT("BFHeldKeys %s kept inert [%s] of %d button keys"), *GetName(),
		*FString::JoinBy(HeldKeys->GetKeys().GetInertKeys(), TEXT(", "), [](const FKey& Key) { return Key.ToString(); }), ButtonKeys.Num());
}

bool ABFPlayerController::IsKeyKeptInert(const FKey& Key) const
{
	return HeldKeys && HeldKeys->GetKeys().IsInert(Key);
}
